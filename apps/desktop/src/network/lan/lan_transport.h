/*
 * @Author: DI JUNKUN
 * @Date: 2026-10-24
 * Copyright (c) 2026 by DI JUNKUN, All Rights Reserved.
 */

#ifndef _LAN_TRANSPORT_H_
#define _LAN_TRANSPORT_H_

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "lan_identity.h"
#include "tailscale_router.h"

namespace crossdesk::lan {
// One network thread; callbacks enqueue bounded value events for the UI-owned
// session manager. No network callback calls MiniRTC or destroys a Peer.
class Transport {
 public:
  struct Channel;
  using ChannelPtr = std::shared_ptr<Channel>;
  struct Event {
    enum Kind { Open, Message, Closed } kind;
    ChannelPtr channel;
    std::string payload;
  };
  explicit Transport(TailnetRouter* tailnet = nullptr);
  ~Transport();
  Transport(const Transport&) = delete;
  Transport& operator=(const Transport&) = delete;
  struct Listener {
    uint64_t id;
    unsigned port;
  };
  // Port zero lets the OS allocate and hold a free port on this address.
  // loopback_tunnel creates an internal 127.0.0.1 listener whose connections
  // come from the embedded Tailscale helper instead of a local NIC.
  Listener Listen(const Identity& identity, const std::string& address,
                  unsigned port, bool loopback_tunnel = false);
  void StopAccept(uint64_t listener);
  ChannelPtr Connect(const DialEndpoint& target,
                     const std::string& expected_key);
  // Dial target through the embedded Tailscale userspace node. target.host is
  // a tailnet IP literal or a MagicDNS name.
  ChannelPtr ConnectTailnet(const DialEndpoint& target,
                            const std::string& expected_key);
  bool Send(const ChannelPtr& channel, std::string message,
            bool discard_on_close = false);
  void Authenticated(const ChannelPtr& channel);
  void Close(const ChannelPtr& channel);
  std::vector<Event> Poll();
  void Shutdown();
  struct Channel {
    uint64_t id = 0, listener = 0;
    bool incoming = false;
    // True when this channel was carried by the embedded Tailscale helper.
    bool tailnet = false;
    // Published by Open, immutable thereafter.
    std::string local_address, remote_address, peer_fingerprint,
        dial_diagnostic, unlock_channel_binding;

   private:
    friend class Transport;
    struct State;
    std::shared_ptr<State> state;
  };

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};
}  // namespace crossdesk::lan

#endif
