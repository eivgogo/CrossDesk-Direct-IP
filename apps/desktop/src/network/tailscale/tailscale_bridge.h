/*
 * Copyright (c) 2026 by DI JUNKUN, All Rights Reserved.
 */

#ifndef _TAILSCALE_BRIDGE_H_
#define _TAILSCALE_BRIDGE_H_

#include <chrono>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "network/lan/tailscale_router.h"

namespace crossdesk {

struct TailscaleConfig {
  bool enabled = false;
  std::string hostname;
  std::string auth_key;
  std::string control_url;
  bool operator==(const TailscaleConfig& other) const {
    return enabled == other.enabled && hostname == other.hostname &&
           auth_key == other.auth_key && control_url == other.control_url;
  }
  bool operator!=(const TailscaleConfig& other) const {
    return !(*this == other);
  }
};

struct TailscalePeerInfo {
  std::string ip;
  std::string hostname;
  std::string dns_name;
  bool online = false;
};

struct TailscaleStatus {
  // disabled, starting, running, error
  std::string state = "disabled";
  std::string error;
  std::string ip;
  std::string ipv6;
  std::string hostname;
  std::string dns_name;
  std::string auth_url;
  std::vector<TailscalePeerInfo> peers;
  int tcp_listen_port = 0;
  int udp_sessions = 0;
  bool running() const { return state == "running" && !ip.empty(); }
};

// Owns the bundled crossdesk-tailscaled helper process (tsnet userspace node)
// and talks to its loopback JSON API. No system Tailscale client or TUN
// adapter is involved.
class TailscaleBridge : public lan::TailnetRouter {
 public:
  TailscaleBridge();
  ~TailscaleBridge() override;
  TailscaleBridge(const TailscaleBridge&) = delete;
  TailscaleBridge& operator=(const TailscaleBridge&) = delete;

  // Applies a new configuration. Restarts the helper only when the effective
  // settings changed.
  void Configure(const TailscaleConfig& config,
                 const std::filesystem::path& state_dir,
                 const std::filesystem::path& log_path);
  // Cheap, throttled status refresh; call from the GUI tick.
  void Poll();
  void Stop();
  const TailscaleStatus& status() const { return status_; }
  const TailscaleConfig& config() const { return config_; }
  std::string DefaultHostname() const;

  // lan::TailnetRouter
  bool active() const override;
  std::string local_ip() const override;
  bool IsTailnetHost(const std::string& host) const override;
  bool OpenTcpForward(const std::string& host, unsigned port, TcpForward& out,
                      std::string& error) override;
  std::string LookupIncomingPeer(unsigned source_port) override;
  bool StartTcpListener(unsigned tailnet_port, unsigned local_port,
                        std::string& error) override;
  void StopTcpListener() override;
  bool AddUdpSession(unsigned local_port, unsigned remote_port,
                     const std::string& peer, std::string& error) override;
  void RemoveUdpSession(unsigned local_port) override;

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
  TailscaleConfig config_;
  TailscaleStatus status_;
};

// True for the Tailscale IPv4 CGNAT range (100.64.0.0/10) and the Tailscale
// IPv6 ULA prefix. Does not require the bridge to be running.
bool IsTailscaleAddressLiteral(const std::string& host);

}  // namespace crossdesk

#endif
