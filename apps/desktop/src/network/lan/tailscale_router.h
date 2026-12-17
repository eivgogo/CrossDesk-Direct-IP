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

#endif
