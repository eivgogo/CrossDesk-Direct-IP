// Verifies the MiniRTC loopback direct-ICE mode used for the embedded
// Tailscale UDP relay: both peers pin 127.0.0.1 and use deterministic fixed
// ports. No TUN or bridge process is needed on the same machine.

#include <atomic>
#include <chrono>
#include <cstdio>
#include <deque>
#include <filesystem>
#include <iostream>
#include <mutex>
#include <string>
#include <thread>

#include <nlohmann/json.hpp>

#include "minirtc.h"

namespace {

struct PeerCtx {
  const char* name = "";
  MiniRtcPeerPtr* peer = nullptr;
  std::mutex mutex;
  std::deque<std::string> outbox;
  std::atomic<bool> connected{false};
  std::atomic<bool> failed{false};
  std::atomic<bool> received{false};
  std::string payload;
};

void OnSignalStatus(MiniRtcSignalStatus, const char*, size_t, void*) {}
void OnNetStatusReport(const char*, size_t, MiniRtcTraversalMode,
                       const MiniRtcNetTrafficStats*, const char*, size_t, void*) {}
void OnConnectionStatus(MiniRtcConnectionStatus status, const char*, size_t,
                        void* user_data) {
  auto* ctx = static_cast<PeerCtx*>(user_data);
  if (status == MiniRtcConnectionStatus::MiniRtcConnectionConnected)
    ctx->connected.store(true);
  if (status == MiniRtcConnectionStatus::MiniRtcConnectionFailed ||
      status == MiniRtcConnectionStatus::MiniRtcConnectionClosed)
    ctx->failed.store(true);
}
void OnError(MiniRtcDirectError error, void* user_data) {
  auto* ctx = static_cast<PeerCtx*>(user_data);
  ctx->failed.store(true);
  std::cerr << ctx->name << " direct error " << static_cast<int>(error) << "\n";
}
int OnSendSignal(const char* message, size_t size, void* user_data) {
  auto* ctx = static_cast<PeerCtx*>(user_data);
  std::lock_guard lock(ctx->mutex);
  ctx->outbox.emplace_back(message, size);
  return 0;
}
void OnReceiveData(const char* data, size_t size, const char*, size_t,
                   const char*, size_t, void* user_data) {
  auto* ctx = static_cast<PeerCtx*>(user_data);
  std::lock_guard lock(ctx->mutex);
  ctx->payload.assign(data, size);
  ctx->received.store(true);
}

MiniRtcParams MakeParams(const char* user_id, void* ctx) {
  MiniRtcParams params{};
  params.hardware_acceleration = false;
  params.native_video_output = false;
  params.enable_srtp = true;
  params.turn_mode = MiniRtcTurnMode::MiniRtcTurnDisabled;
  params.video_content_type = MiniRtcVideoContentType::ScreenContent;
  params.video_quality = MiniRtcVideoQuality::MiniRtcVideoQualityHigh;
  params.video_frame_rate = 60;
  params.video_degradation_preference =
      MiniRtcVideoDegradationPreference::MaintainResolution;
  params.on_signal_status = OnSignalStatus;
  params.on_connection_status = OnConnectionStatus;
  params.on_net_status_report = OnNetStatusReport;
  params.on_receive_data_buffer = OnReceiveData;
  params.user_id = user_id;
  params.user_data = ctx;
  return params;
}

void Pump(PeerCtx& from, PeerCtx& to) {
  std::deque<std::string> messages;
  {
    std::lock_guard lock(from.mutex);
    messages.swap(from.outbox);
  }
  // MiniRTC's direct signal callback emits the transport-level message
  // (transmission_id/user_id/remote_user_id). CrossDesk's SessionManager
  // converts it to its sequenced {version, session_id, type, ...} envelope
  // before calling MiniRtcReceiveDirectSignal; do the same here.
  for (const auto& message : messages) {
    const auto raw = nlohmann::json::parse(message);
    nlohmann::json out;
    const auto type = raw.at("type").get<std::string>();
    out["session_id"] = "loopback-session";
    if (type == "offer" || type == "answer") {
      out["type"] = type;
      out["sdp"] = raw.at("sdp");
    } else {
      out["type"] = "candidate";
      out["ufrag"] = raw.at("ufrag");
      if (raw.at("sdp") == "a=end-of-candidates\r\n")
        out["end_of_candidates"] = true;
      else
        out["candidate"] = raw.at("sdp");
    }
    const auto text = out.dump();
    MiniRtcReceiveDirectSignal(to.peer, text.data(), text.size());
  }
}

}  // namespace

int main() {
  const auto directory =
      std::filesystem::temp_directory_path() / "crossdesk-minirtc-loopback-test";
  std::error_code error;
  std::filesystem::remove_all(directory, error);
  std::filesystem::create_directories(directory);

  PeerCtx a, b;
  a.name = "alice";
  b.name = "bob";
  auto params_a = MakeParams("alice", &a);
  auto params_b = MakeParams("bob", &b);
  a.peer = MiniRtcCreatePeerWithLogDirectory(&params_a, directory.string().c_str());
  b.peer = MiniRtcCreatePeerWithLogDirectory(&params_b, directory.string().c_str());
  if (!a.peer || !b.peer) {
    std::cerr << "cannot create MiniRTC peers\n";
    return 1;
  }
  MiniRtcAddDataStream(a.peer, "loopback-test", true);
  MiniRtcAddDataStream(b.peer, "loopback-test", true);

  MiniRtcDirectOptions a_options{};
  a_options.struct_size = sizeof(a_options);
  a_options.version = 1;
  a_options.local_id = "alice";
  a_options.remote_id = "bob";
  a_options.session_id = "loopback-session";
  a_options.local_address = "127.0.0.1";
  a_options.remote_address = "127.0.0.1";
  a_options.offerer = true;
  a_options.local_udp_port = 20000;
  a_options.loopback_relay = true;
  a_options.send_signal = OnSendSignal;
  a_options.on_error = OnError;
  a_options.context = &a;

  MiniRtcDirectOptions b_options = a_options;
  b_options.local_id = "bob";
  b_options.remote_id = "alice";
  b_options.offerer = false;
  b_options.local_udp_port = 20001;
  b_options.context = &b;

  if (MiniRtcInitDirectPeer(a.peer, &a_options) != 0 ||
      MiniRtcInitDirectPeer(b.peer, &b_options) != 0 ||
      MiniRtcStartDirectSession(a.peer, true) != 0 ||
      MiniRtcStartDirectSession(b.peer, false) != 0) {
    std::cerr << "cannot initialize loopback direct sessions\n";
    return 2;
  }

  const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(15);
  bool sent = false;
  while (std::chrono::steady_clock::now() < deadline) {
    Pump(a, b);
    Pump(b, a);
    if (a.failed.load() || b.failed.load()) break;
    if (a.connected.load() && b.connected.load()) {
      if (!sent) {
        const char message[] = "loopback-relay-ok";
        MiniRtcSendReliableDataFrame(a.peer, message, sizeof(message) - 1,
                                     "loopback-test");
        sent = true;
      }
      if (b.received.load()) break;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }
  const bool ok = a.connected.load() && b.connected.load() && b.received.load() &&
                  b.payload == "loopback-relay-ok";
  if (!ok) {
    std::cerr << "loopback relay test failed: a.connected=" << a.connected.load()
              << " b.connected=" << b.connected.load()
              << " received=" << b.received.load() << "\n";
  }

  MiniRtcCloseDirectSession(a.peer);
  MiniRtcCloseDirectSession(b.peer);
  MiniRtcDestroyPeer(&a.peer);
  MiniRtcDestroyPeer(&b.peer);
  std::filesystem::remove_all(directory, error);
  if (!ok) return 3;
  std::cout << "minirtc_loopback_relay_test passed\n";
  return 0;
}
