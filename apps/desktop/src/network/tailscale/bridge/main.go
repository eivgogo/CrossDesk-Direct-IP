// crossdesk-tailscaled embeds a Tailscale node through tsnet (userspace
// networking, no TUN device) and exposes the small loopback control API that
// CrossDesk uses to tunnel its direct-IP transport over the tailnet.
//
// The helper is started and stopped by CrossDesk. It never opens a system
// network interface and does not need administrator privileges.
package main

import (
	"context"
	"encoding/json"
	"errors"
	"flag"
	"fmt"
	"io"
	"log"
	"net"
	"net/http"
	"net/netip"
	"os"
	"os/signal"
	"strconv"
	"strings"
	"sync"
	"syscall"
	"time"

	"tailscale.com/ipn/ipnstate"
	"tailscale.com/net/netns"
	"tailscale.com/tsnet"
)

const (
	// tcpPeerTTL bounds how long a loopback source-port to tailnet-peer
	// association stays available for CrossDesk's lookup.
	tcpPeerTTL = 60 * time.Second
)

type peerInfo struct {
	IP       string `json:"ip"`
	Hostname string `json:"hostname"`
	DNSName  string `json:"dns_name"`
	Online   bool   `json:"online"`
}

type snapshot struct {
	State         string     `json:"state"`
	Error         string     `json:"error,omitempty"`
	IP            string     `json:"ip,omitempty"`
	IPv6          string     `json:"ipv6,omitempty"`
	Hostname      string     `json:"hostname"`
	DNSName       string     `json:"dns_name,omitempty"`
	AuthURL       string     `json:"auth_url,omitempty"`
	TUN           bool       `json:"tun"`
	Peers         []peerInfo `json:"peers,omitempty"`
	TCPListenPort int        `json:"tcp_listen_port,omitempty"`
	UDPSessions   int        `json:"udp_sessions,omitempty"`
}

type tcpForward struct {
	ln        net.Listener
	target    string
	port      int
	stop      chan struct{}
	closeOnce sync.Once
}

func (f *tcpForward) close() {
	f.closeOnce.Do(func() {
		close(f.stop)
		f.ln.Close()
	})
}

type udpSession struct {
	localPort  int
	remotePort int
	peerIP     string
	tsIn       net.PacketConn
	lo         *net.UDPConn
	tsOut      net.Conn
	done       chan struct{}
	closeOnce  sync.Once
}

func (s *udpSession) close() {
	s.closeOnce.Do(func() {
		close(s.done)
		s.tsIn.Close()
		s.lo.Close()
		s.tsOut.Close()
	})
}

type peerPortEntry struct {
	peer    string
	expires time.Time
}

type app struct {
	stateDir string
	hostname string

	mu        sync.Mutex
	srv       *tsnet.Server
	state     string
	lastError string
	ip4       string
	ip6       string
	dnsName   string
	authURL   string
	peers     []peerInfo

	tcpMu      sync.Mutex
	tcpForward *tcpForward

	peerMu     sync.Mutex
	peerByPort map[int]peerPortEntry

	udpMu       sync.Mutex
	udpSessions map[int]*udpSession
}

func newApp(stateDir, hostname string) *app {
	return &app{
		stateDir:    stateDir,
		hostname:    hostname,
		state:       "starting",
		peerByPort:  make(map[int]peerPortEntry),
		udpSessions: make(map[int]*udpSession),
	}
}

func (a *app) setError(err error) {
	a.mu.Lock()
	defer a.mu.Unlock()
	a.state = "error"
	a.lastError = err.Error()
}

func (a *app) snapshot() snapshot {
	a.mu.Lock()
	defer a.mu.Unlock()
	a.udpMu.Lock()
	udp := len(a.udpSessions)
	a.udpMu.Unlock()
	a.tcpMu.Lock()
	tcpPort := 0
	if a.tcpForward != nil {
		tcpPort = a.tcpForward.port
	}
	a.tcpMu.Unlock()
	peers := make([]peerInfo, len(a.peers))
	copy(peers, a.peers)
	return snapshot{
		State:         a.state,
		Error:         a.lastError,
		IP:            a.ip4,
		IPv6:          a.ip6,
		Hostname:      a.hostname,
		DNSName:       a.dnsName,
		AuthURL:       a.authURL,
		TUN:           false,
		Peers:         peers,
		TCPListenPort: tcpPort,
		UDPSessions:   udp,
	}
}

func (a *app) start(authKey, controlURL string) error {
	if err := os.MkdirAll(a.stateDir, 0o700); err != nil {
		return fmt.Errorf("create state directory: %w", err)
	}
	// On macOS tsnet binds control-plane sockets to the physical interface of
	// the default route. With a fake-IP TUN proxy (Clash/Surge etc.) that
	// binding sends the connection around the TUN and the dial hangs forever.
	// Let the OS route decide unless explicitly disabled for debugging.
	if os.Getenv("CROSSDESK_TAILSCALE_DISABLE_BIND") != "0" {
		netns.SetDisableBindConnToInterface(log.Printf, true)
	}
	debug := os.Getenv("CROSSDESK_TAILSCALE_DEBUG") == "1"
	debugLog := func(format string, args ...any) {}
	if debug {
		debugLog = func(format string, args ...any) {
			line := fmt.Sprintf(format, args...)
			if authKey != "" {
				line = strings.ReplaceAll(line, authKey, "<redacted>")
			}
			log.Printf("tsnet: %s", line)
		}
	}
	srv := &tsnet.Server{
		Dir:        a.stateDir,
		Hostname:   a.hostname,
		AuthKey:    authKey,
		ControlURL: controlURL,
		Ephemeral:  false,
		Logf:       debugLog,
		UserLogf:   func(format string, args ...any) { log.Printf(format, args...) },
	}
	a.mu.Lock()
	a.srv = srv
	a.mu.Unlock()
	if err := srv.Start(); err != nil {
		a.setError(err)
		return err
	}

	ctx := context.Background()
	go func() {
		// Up blocks until the node is authenticated and running. An invalid
		// auth key or an unreachable control server surfaces here.
		st, err := srv.Up(ctx)
		if err != nil {
			if ctx.Err() == nil {
				a.setError(err)
			}
			return
		}
		a.applyStatus(st)
	}()
	go a.watchStatus(ctx)
	return nil
}

func (a *app) watchStatus(ctx context.Context) {
	for {
		select {
		case <-ctx.Done():
			return
		case <-time.After(500 * time.Millisecond):
		}
		a.mu.Lock()
		srv := a.srv
		running := a.state == "running"
		a.mu.Unlock()
		if srv == nil {
			return
		}
		lc, err := srv.LocalClient()
		if err != nil {
			continue
		}
		st, err := lc.Status(ctx)
		if err != nil || st == nil {
			continue
		}
		a.applyStatus(st)
		if running {
			// Peer list changes slowly; keep polling at the same cheap rate.
		}
	}
}

func (a *app) applyStatus(st *ipnstate.Status) {
	a.mu.Lock()
	defer a.mu.Unlock()
	if st == nil {
		return
	}
	if st.AuthURL != "" {
		a.authURL = st.AuthURL
	}
	if st.Self != nil && st.Self.DNSName != "" {
		a.dnsName = strings.TrimSuffix(st.Self.DNSName, ".")
	}
	var ip4, ip6 string
	for _, ip := range st.TailscaleIPs {
		if ip.Is4() && ip4 == "" {
			ip4 = ip.String()
		} else if ip.Is6() && ip6 == "" {
			ip6 = ip.String()
		}
	}
	if ip4 != "" {
		a.ip4 = ip4
	}
	if ip6 != "" {
		a.ip6 = ip6
	}
	peers := make([]peerInfo, 0, len(st.Peer))
	for _, p := range st.Peer {
		if p == nil || len(p.TailscaleIPs) == 0 {
			continue
		}
		info := peerInfo{
			IP:       p.TailscaleIPs[0].String(),
			Hostname: p.HostName,
			DNSName:  strings.TrimSuffix(p.DNSName, "."),
			Online:   p.Online,
		}
		peers = append(peers, info)
	}
	a.peers = peers
	if st.BackendState == "Running" {
		a.state = "running"
		a.lastError = ""
	} else if a.state != "error" && a.state != "running" {
		a.state = "starting"
	}
}

func (a *app) shutdown() {
	a.mu.Lock()
	srv := a.srv
	a.srv = nil
	a.mu.Unlock()

	a.tcpMu.Lock()
	if a.tcpForward != nil {
		a.tcpForward.close()
		a.tcpForward = nil
	}
	a.tcpMu.Unlock()

	a.udpMu.Lock()
	for _, s := range a.udpSessions {
		s.close()
	}
	a.udpSessions = map[int]*udpSession{}
	a.udpMu.Unlock()

	if srv != nil {
		srv.Close()
	}
}

// resolvePeer turns a tailnet IP or MagicDNS name into the peer's IP address.
func (a *app) resolvePeer(host string) (string, error) {
	host = strings.TrimSuffix(strings.TrimSpace(host), ".")
	if host == "" {
		return "", errors.New("empty host")
	}
	if ip, err := netip.ParseAddr(host); err == nil {
		return ip.String(), nil
	}
	lower := strings.ToLower(host)
	a.mu.Lock()
	defer a.mu.Unlock()
	for _, p := range a.peers {
		if p.IP == "" {
			continue
		}
		names := []string{p.Hostname, p.DNSName}
		if p.DNSName != "" {
			if i := strings.IndexByte(p.DNSName, '.'); i > 0 {
				names = append(names, p.DNSName[:i])
			}
		}
		for _, name := range names {
			if name != "" && strings.ToLower(name) == lower {
				return p.IP, nil
			}
		}
	}
	return "", fmt.Errorf("unknown tailnet peer %q", host)
}

func (a *app) setTCPListener(port, localPort int) error {
	if port <= 0 || port > 65535 || localPort <= 0 || localPort > 65535 {
		return errors.New("invalid port")
	}
	a.mu.Lock()
	srv := a.srv
	state := a.state
	ip4 := a.ip4
	a.mu.Unlock()
	if srv == nil || state != "running" {
		return errors.New("tailnet is not running")
	}
	a.tcpMu.Lock()
	defer a.tcpMu.Unlock()
	if a.tcpForward != nil {
		if a.tcpForward.port == port && a.tcpForward.target == fmt.Sprintf("127.0.0.1:%d", localPort) {
			return nil
		}
		a.tcpForward.close()
		a.tcpForward = nil
	}
	ln, err := srv.Listen("tcp", fmt.Sprintf(":%d", port))
	if err != nil {
		return fmt.Errorf("listen on tailnet :%d: %w", port, err)
	}
	f := &tcpForward{
		ln:     ln,
		port:   port,
		target: fmt.Sprintf("127.0.0.1:%d", localPort),
		stop:   make(chan struct{}),
	}
	a.tcpForward = f
	log.Printf("tailnet tcp listener %s:%d -> %s", ip4, port, f.target)
	go a.acceptTCP(f)
	return nil
}

func (a *app) acceptTCP(f *tcpForward) {
	for {
		conn, err := f.ln.Accept()
		if err != nil {
			return
		}
		select {
		case <-f.stop:
			conn.Close()
			return
		default:
		}
		go a.forwardTCP(conn, f.target)
	}
}

func hostOnly(addr net.Addr) string {
	if addr == nil {
		return ""
	}
	host, _, err := net.SplitHostPort(addr.String())
	if err != nil {
		return addr.String()
	}
	if i := strings.IndexByte(host, '%'); i >= 0 {
		host = host[:i]
	}
	return host
}

func (a *app) forwardTCP(peerConn net.Conn, target string) {
	defer peerConn.Close()
	peer := hostOnly(peerConn.RemoteAddr())
	local, err := net.DialTimeout("tcp4", target, 5*time.Second)
	if err != nil {
		log.Printf("tailnet tcp: dial local %s: %v", target, err)
		return
	}
	defer local.Close()
	if tcp, ok := local.LocalAddr().(*net.TCPAddr); ok {
		a.peerMu.Lock()
		a.peerByPort[tcp.Port] = peerPortEntry{peer: peer, expires: time.Now().Add(tcpPeerTTL)}
		a.peerMu.Unlock()
	}
	pipeBoth(peerConn, local)
}

func pipeBoth(a, b net.Conn) {
	done := make(chan struct{}, 2)
	cp := func(dst, src net.Conn) {
		_, _ = io.Copy(dst, src)
		if cw, ok := dst.(interface{ CloseWrite() error }); ok {
			_ = cw.CloseWrite()
		}
		done <- struct{}{}
	}
	go cp(a, b)
	go cp(b, a)
	<-done
	_ = a.SetDeadline(time.Now())
	_ = b.SetDeadline(time.Now())
	<-done
}

func (a *app) lookupPeerByPort(port int) (string, bool) {
	a.peerMu.Lock()
	defer a.peerMu.Unlock()
	now := time.Now()
	for p, entry := range a.peerByPort {
		if entry.expires.Before(now) {
			delete(a.peerByPort, p)
		}
	}
	entry, ok := a.peerByPort[port]
	return entry.peer, ok
}

func (a *app) addUDP(localPort, remotePort int, peer string) error {
	if localPort <= 0 || localPort > 65535 || remotePort <= 0 || remotePort > 65535 {
		return errors.New("invalid port")
	}
	if localPort == remotePort {
		return errors.New("local and remote UDP ports must differ")
	}
	ip, err := a.resolvePeer(peer)
	if err != nil {
		return err
	}
	if net.ParseIP(ip).To4() == nil {
		return errors.New("tailnet UDP relay requires an IPv4 peer")
	}
	a.mu.Lock()
	srv := a.srv
	ip4 := a.ip4
	state := a.state
	a.mu.Unlock()
	if srv == nil || state != "running" || ip4 == "" {
		return errors.New("tailnet is not running")
	}
	a.udpMu.Lock()
	if _, exists := a.udpSessions[localPort]; exists {
		a.udpMu.Unlock()
		return fmt.Errorf("udp session on port %d already exists", localPort)
	}
	a.udpMu.Unlock()

	ctx, cancel := context.WithTimeout(context.Background(), 10*time.Second)
	defer cancel()
	tsIn, err := srv.ListenPacket("udp4", net.JoinHostPort(ip4, strconv.Itoa(localPort)))
	if err != nil {
		return fmt.Errorf("listen tailnet udp %s:%d: %w", ip4, localPort, err)
	}
	cleanup := func() {
		tsIn.Close()
	}
	// A single loopback socket owns the peer's advertised candidate port. It
	// both receives this node's outbound MiniRTC datagrams and sends incoming
	// tailnet datagrams to the local MiniRTC socket. Reusing the socket keeps
	// the source port equal to the advertised candidate port; using a fresh
	// ephemeral socket here makes ICE learn a peer-reflexive port that points
	// at this machine instead of the remote peer.
	lo, err := net.ListenUDP("udp4", &net.UDPAddr{
		IP:   net.IPv4(127, 0, 0, 1),
		Port: remotePort,
	})
	if err != nil {
		cleanup()
		return fmt.Errorf("listen loopback udp 127.0.0.1:%d: %w", remotePort, err)
	}
	tsOut, err := srv.Dial(ctx, "udp4", net.JoinHostPort(ip, strconv.Itoa(remotePort)))
	if err != nil {
		cleanup()
		lo.Close()
		return fmt.Errorf("dial tailnet udp %s:%d: %w", ip, remotePort, err)
	}
	s := &udpSession{
		localPort:  localPort,
		remotePort: remotePort,
		peerIP:     ip,
		tsIn:       tsIn,
		lo:         lo,
		tsOut:      tsOut,
		done:       make(chan struct{}),
	}
	a.udpMu.Lock()
	a.udpSessions[localPort] = s
	a.udpMu.Unlock()

	go func() {
		buf := make([]byte, 65535)
		target := &net.UDPAddr{IP: net.IPv4(127, 0, 0, 1), Port: localPort}
		for {
			n, _, err := s.tsIn.ReadFrom(buf)
			if err != nil {
				return
			}
			if _, err := s.lo.WriteToUDP(buf[:n], target); err != nil {
				return
			}
		}
	}()
	go func() {
		buf := make([]byte, 65535)
		for {
			n, from, err := s.lo.ReadFromUDP(buf)
			if err != nil {
				return
			}
			if !from.IP.IsLoopback() || from.Port != localPort {
				continue
			}
			if _, err := s.tsOut.Write(buf[:n]); err != nil {
				return
			}
		}
	}()
	go func() {
		buf := make([]byte, 512)
		for {
			if _, err := s.tsOut.Read(buf); err != nil {
				return
			}
		}
	}()
	log.Printf("tailnet udp relay %s:%d <-> 127.0.0.1:%d (peer %s:%d)", ip4, localPort, remotePort, ip, remotePort)
	return nil
}

func (a *app) removeUDP(localPort int) bool {
	a.udpMu.Lock()
	s, ok := a.udpSessions[localPort]
	if ok {
		delete(a.udpSessions, localPort)
	}
	a.udpMu.Unlock()
	if ok {
		s.close()
	}
	return ok
}

func writeJSON(w http.ResponseWriter, status int, v any) {
	w.Header().Set("Content-Type", "application/json")
	w.WriteHeader(status)
	_ = json.NewEncoder(w).Encode(v)
}

func decodeJSON(r *http.Request, v any) error {
	if r.Body == nil {
		return errors.New("missing body")
	}
	dec := json.NewDecoder(io.LimitReader(r.Body, 64*1024))
	return dec.Decode(v)
}

func (a *app) routes() http.Handler {
	mux := http.NewServeMux()
	mux.HandleFunc("/status", func(w http.ResponseWriter, r *http.Request) {
		if r.Method != http.MethodGet {
			writeJSON(w, http.StatusMethodNotAllowed, map[string]any{"error": "GET required"})
			return
		}
		writeJSON(w, http.StatusOK, a.snapshot())
	})
	mux.HandleFunc("/tcp/listen", func(w http.ResponseWriter, r *http.Request) {
		if r.Method != http.MethodPost {
			writeJSON(w, http.StatusMethodNotAllowed, map[string]any{"error": "POST required"})
			return
		}
		var req struct {
			Port      int `json:"port"`
			LocalPort int `json:"local_port"`
		}
		if err := decodeJSON(r, &req); err != nil {
			writeJSON(w, http.StatusBadRequest, map[string]any{"error": err.Error()})
			return
		}
		if err := a.setTCPListener(req.Port, req.LocalPort); err != nil {
			writeJSON(w, http.StatusConflict, map[string]any{"error": err.Error()})
			return
		}
		writeJSON(w, http.StatusOK, map[string]any{"ok": true})
	})
	mux.HandleFunc("/tcp/unlisten", func(w http.ResponseWriter, r *http.Request) {
		if r.Method != http.MethodPost {
			writeJSON(w, http.StatusMethodNotAllowed, map[string]any{"error": "POST required"})
			return
		}
		a.tcpMu.Lock()
		if a.tcpForward != nil {
			a.tcpForward.close()
			a.tcpForward = nil
		}
		a.tcpMu.Unlock()
		writeJSON(w, http.StatusOK, map[string]any{"ok": true})
	})
	mux.HandleFunc("/tcp/peer", func(w http.ResponseWriter, r *http.Request) {
		if r.Method != http.MethodGet {
			writeJSON(w, http.StatusMethodNotAllowed, map[string]any{"error": "GET required"})
			return
		}
		port, err := strconv.Atoi(r.URL.Query().Get("port"))
		if err != nil || port <= 0 || port > 65535 {
			writeJSON(w, http.StatusBadRequest, map[string]any{"error": "invalid port"})
			return
		}
		peer, ok := a.lookupPeerByPort(port)
		if !ok {
			writeJSON(w, http.StatusNotFound, map[string]any{"error": "unknown loopback source port"})
			return
		}
		writeJSON(w, http.StatusOK, map[string]any{"peer": peer})
	})
	mux.HandleFunc("/tcp/dial", func(w http.ResponseWriter, r *http.Request) {
		if r.Method != http.MethodPost {
			writeJSON(w, http.StatusMethodNotAllowed, map[string]any{"error": "POST required"})
			return
		}
		var req struct {
			Host string `json:"host"`
			Port int    `json:"port"`
		}
		if err := decodeJSON(r, &req); err != nil {
			writeJSON(w, http.StatusBadRequest, map[string]any{"error": err.Error()})
			return
		}
		if req.Port <= 0 || req.Port > 65535 {
			writeJSON(w, http.StatusBadRequest, map[string]any{"error": "invalid port"})
			return
		}
		peer, err := a.resolvePeer(req.Host)
		if err != nil {
			writeJSON(w, http.StatusNotFound, map[string]any{"error": err.Error()})
			return
		}
		a.mu.Lock()
		srv := a.srv
		state := a.state
		ip4 := a.ip4
		a.mu.Unlock()
		if srv == nil || state != "running" || ip4 == "" {
			writeJSON(w, http.StatusConflict, map[string]any{"error": "tailnet is not running"})
			return
		}
		ln, err := net.Listen("tcp4", "127.0.0.1:0")
		if err != nil {
			writeJSON(w, http.StatusInternalServerError, map[string]any{"error": err.Error()})
			return
		}
		loopPort := ln.Addr().(*net.TCPAddr).Port
		go func() {
			ctx, cancel := context.WithTimeout(context.Background(), 10*time.Second)
			defer cancel()
			remote, err := srv.Dial(ctx, "tcp", net.JoinHostPort(req.Host, strconv.Itoa(req.Port)))
			if err != nil {
				ln.Close()
				log.Printf("tailnet tcp dial %s:%d: %v", req.Host, req.Port, err)
				return
			}
			if tl, ok := ln.(*net.TCPListener); ok {
				_ = tl.SetDeadline(time.Now().Add(12 * time.Second))
			}
			local, err := ln.Accept()
			ln.Close()
			if err != nil {
				remote.Close()
				return
			}
			pipeBoth(local, remote)
		}()
		writeJSON(w, http.StatusOK, map[string]any{"port": loopPort, "peer": peer, "local": ip4})
	})
	mux.HandleFunc("/udp/session", func(w http.ResponseWriter, r *http.Request) {
		if r.Method == http.MethodDelete {
			port, _ := strconv.Atoi(r.URL.Query().Get("local_port"))
			a.removeUDP(port)
			writeJSON(w, http.StatusOK, map[string]any{"ok": true})
			return
		}
		if r.Method != http.MethodPost {
			writeJSON(w, http.StatusMethodNotAllowed, map[string]any{"error": "POST or DELETE required"})
			return
		}
		var req struct {
			LocalPort  int    `json:"local_port"`
			RemotePort int    `json:"remote_port"`
			Peer       string `json:"peer"`
		}
		if err := decodeJSON(r, &req); err != nil {
			writeJSON(w, http.StatusBadRequest, map[string]any{"error": err.Error()})
			return
		}
		if err := a.addUDP(req.LocalPort, req.RemotePort, req.Peer); err != nil {
			writeJSON(w, http.StatusConflict, map[string]any{"error": err.Error()})
			return
		}
		writeJSON(w, http.StatusOK, map[string]any{"ok": true})
	})
	return mux
}

func main() {
	var (
		stateDir   = flag.String("state-dir", "", "directory for tsnet node state")
		hostname   = flag.String("hostname", "", "Tailscale node hostname")
		authKey    = flag.String("auth-key", "", "Tailscale auth key")
		controlURL = flag.String("control-url", "", "Tailscale control URL (empty for the default)")
		apiListen  = flag.String("api-listen", "127.0.0.1:0", "loopback address for the control API")
	)
	flag.Parse()
	// CrossDesk passes the auth key and optional control URL through the
	// child environment on POSIX so the credential is not visible in argv.
	if *authKey == "" {
		*authKey = os.Getenv("CROSSDESK_TAILSCALE_AUTHKEY")
	}
	if *controlURL == "" {
		*controlURL = os.Getenv("CROSSDESK_TAILSCALE_CONTROL_URL")
	}
	if *stateDir == "" || *hostname == "" {
		fmt.Fprintln(os.Stderr, "state-dir and hostname are required")
		os.Exit(2)
	}
	log.SetFlags(log.Ldate | log.Ltime | log.Lmicroseconds)
	a := newApp(*stateDir, *hostname)
	log.Printf("starting embedded Tailscale node (auth key configured: %t, custom control URL: %t)",
		*authKey != "", *controlURL != "")
	if err := a.start(*authKey, *controlURL); err != nil {
		log.Printf("tsnet start failed: %v", err)
	}

	apiLn, err := net.Listen("tcp4", *apiListen)
	if err != nil {
		log.Printf("control API listen failed: %v", err)
		os.Exit(1)
	}
	apiPort := apiLn.Addr().(*net.TCPAddr).Port
	// CrossDesk reads this single line to discover the loopback API port.
	fmt.Printf("{\"api\":\"127.0.0.1:%d\",\"pid\":%d}\n", apiPort, os.Getpid())
	_ = os.Stdout.Sync()

	httpSrv := &http.Server{Handler: a.routes()}
	go func() {
		_ = httpSrv.Serve(apiLn)
	}()

	// CrossDesk keeps the write end of this pipe open for the lifetime of the
	// helper. EOF means the parent exited (including a crash): shut the node
	// down instead of leaving an orphaned helper behind.
	go func() {
		var buf [64]byte
		for {
			if _, err := os.Stdin.Read(buf[:]); err != nil {
				// The parent exited or closed our stdin. tsnet persists its node
				// state continuously; exit immediately so CrossDesk shutdown is
				// not held up by tailscale's multi-second Close sequence.
				os.Exit(0)
			}
		}
	}()

	sig := make(chan os.Signal, 2)
	signal.Notify(sig, syscall.SIGINT, syscall.SIGTERM)
	<-sig
	go a.shutdown()
	time.Sleep(500 * time.Millisecond)
	os.Exit(0)
}
