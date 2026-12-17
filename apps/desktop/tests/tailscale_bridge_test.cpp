// Unit tests for the embedded Tailscale bridge helpers that do not require a
// live tailnet. End-to-end verification uses the bundled Go helper with a
// real auth key (see docs/TAILSCALE.md).

#include <cassert>
#include <cctype>
#include <filesystem>
#include <iostream>
#include <string>
#include <thread>
#include <chrono>

#include "network/tailscale/tailscale_bridge.h"

namespace {

bool LooksLikeDnsLabel(const std::string& value) {
  if (value.empty() || value.size() > 63) return false;
  if (value.front() == '-' || value.back() == '-') return false;
  for (unsigned char c : value) {
    if (!std::isalnum(c) && c != '-') return false;
  }
  return true;
}

}  // namespace

int main(int argc, char** argv) {
  using crossdesk::IsTailscaleAddressLiteral;
  using crossdesk::TailscaleBridge;
  using crossdesk::TailscaleConfig;

  // Tailscale IPv4 CGNAT range 100.64.0.0/10 and IPv6 ULA prefix.
  assert(IsTailscaleAddressLiteral("100.64.0.1"));
  assert(IsTailscaleAddressLiteral("100.127.255.254"));
  assert(!IsTailscaleAddressLiteral("100.63.255.255"));
  assert(!IsTailscaleAddressLiteral("100.128.0.1"));
  assert(!IsTailscaleAddressLiteral("192.168.1.10"));
  assert(IsTailscaleAddressLiteral("fd7a:115c:a1e0::1"));
  assert(IsTailscaleAddressLiteral("FD7A:115C:A1E0:0000::1"));
  assert(!IsTailscaleAddressLiteral("fd00::1"));

  TailscaleBridge bridge;
  assert(bridge.status().state == "disabled");
  assert(!bridge.active());
  assert(bridge.local_ip().empty());
  assert(bridge.LookupIncomingPeer(12345).empty());

  const auto default_hostname = bridge.DefaultHostname();
  assert(LooksLikeDnsLabel(default_hostname));

  // Configuring disabled state must not spawn a helper and must stay disabled.
  TailscaleConfig disabled;
  const auto directory =
      std::filesystem::temp_directory_path() / "crossdesk-tailscale-test";
  std::error_code error;
  std::filesystem::remove_all(directory, error);
  bridge.Configure(disabled, directory, directory / "bridge.log");
  assert(bridge.status().state == "disabled");
  assert(!bridge.active());

  // A disabled bridge does not resolve peer hostnames, but numeric Tailscale
  // literals are still recognized as tailnet targets.
  assert(bridge.IsTailnetHost("100.64.0.1"));
  assert(!bridge.IsTailnetHost("instabox"));

  bridge.Stop();
  assert(bridge.status().state == "disabled");

  // Exercise the real Go helper when it was built next to this test (the
  // normal xmake layout). Without an auth key tsnet should stay in the
  // "starting" (login) state rather than exiting; the bridge must hand-shake
  // with it, poll its status and stop it cleanly.
  if (argc > 0 && argv[0]) {
    const auto executable = std::filesystem::weakly_canonical(argv[0]);
    const auto helper = executable.parent_path() / "crossdesk-tailscaled";
    if (std::filesystem::exists(helper)) {
      std::filesystem::create_directories(directory);
      TailscaleConfig enabled;
      enabled.enabled = true;
      enabled.hostname = "crossdesk-bridge-test";
      bridge.Configure(enabled, directory, directory / "bridge.log");
      for (int i = 0; i < 20; ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        bridge.Poll();
        if (bridge.status().state != "starting") break;
      }
      assert(bridge.status().state == "starting" ||
             bridge.status().state == "running" ||
             bridge.status().state == "error");
      assert(bridge.status().hostname == "crossdesk-bridge-test");
      std::cout << "helper state: " << bridge.status().state
                << (bridge.status().error.empty() ? "" : " (" + bridge.status().error + ")")
                << "\n";
      bridge.Stop();
      assert(bridge.status().state == "disabled");
      assert(std::filesystem::exists(directory / "bridge.log"));
      std::filesystem::remove_all(directory, error);
    } else {
      std::cout << "crossdesk-tailscaled not built next to test; skipping helper spawn\n";
    }
  }

  std::cout << "tailscale_bridge_test passed\n";
  return 0;
}
