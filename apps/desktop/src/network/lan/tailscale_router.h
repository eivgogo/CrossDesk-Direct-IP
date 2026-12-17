/*
 * Copyright (c) 2026 by DI JUNKUN, All Rights Reserved.
 */

#ifndef _TAILSCALE_ROUTER_H_
#define _TAILSCALE_ROUTER_H_

#include <string>

namespace crossdesk::lan {

// Narrow interface the LAN transport uses to reach an embedded Tailscale
// (tsnet) userspace node. Implemented by crossdesk::TailscaleBridge.
class TailnetRouter {
 public:
  virtual ~TailnetRouter() = default;
  struct TcpForward {
    unsigned port = 0;
    std::string peer;
    std::string local;
  };
  virtual bool active() const = 0;
  virtual std::string local_ip() const = 0;
  virtual bool IsTailnetHost(const std::string& host) const = 0;
  // Ask the bridge for a loopback TCP forwarder to host:port on the tailnet.
  virtual bool OpenTcpForward(const std::string& host, unsigned port,
                              TcpForward& out, std::string& error) = 0;
  // Incoming tsnet connections are forwarded to CrossDesk's loopback tunnel
  // listener. Resolve the tailnet peer by the forwarder's loopback source port.
  virtual std::string LookupIncomingPeer(unsigned source_port) = 0;
  // Publish the CrossDesk listener on the tailnet port and forward to the
  // loopback listener. Only one TCP listener is active at a time.
  virtual bool StartTcpListener(unsigned tailnet_port, unsigned local_port,
                                std::string& error) = 0;
  virtual void StopTcpListener() = 0;
  // UDP relay for MiniRTC's loopback direct-ICE mode.
  virtual bool AddUdpSession(unsigned local_port, unsigned remote_port,
                             const std::string& peer, std::string& error) = 0;
  virtual void RemoveUdpSession(unsigned local_port) = 0;
};

}  // namespace crossdesk::lan


namespace crossdesk {

// True for the Tailscale IPv4 CGNAT range (100.64.0.0/10) and the Tailscale
// IPv6 ULA prefix. Kept header-only so mobile builds that reuse the LAN
// transport do not need to compile the desktop Tailscale bridge.
inline bool IsTailscaleAddressLiteral(const std::string& host) {
  std::string trimmed = host;
  while (!trimmed.empty() && trimmed.back() == '.') trimmed.pop_back();
  unsigned char bytes[4] = {0, 0, 0, 0};
  int parts = 0;
  size_t start = 0;
  bool ipv4 = true;
  for (size_t i = 0; i <= trimmed.size() && ipv4; ++i) {
    if (i != trimmed.size() && trimmed[i] != '.') continue;
    const size_t length = i - start;
    if (length == 0 || length > 3 || parts >= 4) {
      ipv4 = false;
      break;
    }
    unsigned value = 0;
    for (size_t j = start; j < i; ++j) {
      const unsigned char c = static_cast<unsigned char>(trimmed[j]);
      if (c < '0' || c > '9') {
        ipv4 = false;
        break;
      }
      value = value * 10 + static_cast<unsigned>(c - '0');
    }
    if (!ipv4 || value > 255) {
      ipv4 = false;
      break;
    }
    bytes[parts++] = static_cast<unsigned char>(value);
    start = i + 1;
  }
  if (ipv4 && parts == 4)
    return bytes[0] == 100 && (bytes[1] & 0xC0) == 64;
  std::string lower = trimmed;
  for (char& c : lower)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  return lower.rfind("fd7a:115c:a1e0:", 0) == 0;
}

}  // namespace crossdesk

#endif
