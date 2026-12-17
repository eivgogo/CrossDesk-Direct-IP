package main

import (
	"encoding/json"
	"net/http"
	"net/http/httptest"
	"strings"
	"testing"
	"time"
)

func TestResolvePeerMatchesHostnameAndMagicDNS(t *testing.T) {
	a := newApp(t.TempDir(), "instabox")
	a.peers = []peerInfo{{
		IP:       "100.64.1.2",
		Hostname: "InstaBox",
		DNSName:  "instabox.tail1234.ts.net",
		Online:   true,
	}}
	for _, host := range []string{
		"instabox", "INSTABOX", "instabox.tail1234.ts.net",
		"instabox.tail1234.ts.net.", "100.64.1.2",
	} {
		ip, err := a.resolvePeer(host)
		if err != nil || ip != "100.64.1.2" {
			t.Fatalf("resolvePeer(%q) = %q, %v", host, ip, err)
		}
	}
	if _, err := a.resolvePeer("unknown"); err == nil {
		t.Fatal("unknown peer must not resolve")
	}
}

func TestUDPValidationRejectsInvalidPorts(t *testing.T) {
	a := newApp(t.TempDir(), "instabox")
	if err := a.addUDP(0, 20001, "100.64.1.2"); err == nil {
		t.Fatal("expected invalid local port")
	}
	if err := a.addUDP(20000, 20000, "100.64.1.2"); err == nil {
		t.Fatal("expected equal ports to be rejected")
	}
	if err := a.addUDP(20000, 20001, "100.64.1.2"); err == nil ||
		!strings.Contains(err.Error(), "not running") {
		t.Fatalf("expected not running error, got %v", err)
	}
}

func TestStatusAndPeerEndpoints(t *testing.T) {
	a := newApp(t.TempDir(), "instabox")
	a.mu.Lock()
	a.state = "running"
	a.ip4 = "100.64.1.1"
	a.mu.Unlock()
	handler := a.routes()

	request := httptest.NewRequest(http.MethodGet, "/status", nil)
	recorder := httptest.NewRecorder()
	handler.ServeHTTP(recorder, request)
	if recorder.Code != http.StatusOK {
		t.Fatalf("status code %d", recorder.Code)
	}
	var status snapshot
	if err := json.Unmarshal(recorder.Body.Bytes(), &status); err != nil {
		t.Fatal(err)
	}
	if status.State != "running" || status.IP != "100.64.1.1" || status.TUN {
		t.Fatalf("unexpected status %+v", status)
	}

	a.peerMu.Lock()
	a.peerByPort[4567] = peerPortEntry{peer: "100.64.1.2", expires: time.Now().Add(time.Hour)}
	a.peerMu.Unlock()
	request = httptest.NewRequest(http.MethodGet, "/tcp/peer?port=4567", nil)
	recorder = httptest.NewRecorder()
	handler.ServeHTTP(recorder, request)
	if recorder.Code != http.StatusOK || !strings.Contains(recorder.Body.String(), "100.64.1.2") {
		t.Fatalf("peer lookup: %d %s", recorder.Code, recorder.Body.String())
	}
}

func TestListenRequiresRunningNode(t *testing.T) {
	a := newApp(t.TempDir(), "instabox")
	request := httptest.NewRequest(http.MethodPost, "/tcp/listen",
		strings.NewReader(`{"port":52888,"local_port":12345}`))
	recorder := httptest.NewRecorder()
	a.routes().ServeHTTP(recorder, request)
	if recorder.Code == http.StatusOK {
		t.Fatal("listener must not start before the tailnet is running")
	}
}
