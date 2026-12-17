#include "config_center.h"
#include "common/private_file.h"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <cstring>
#include <cstdint>
#include <filesystem>
#include <nlohmann/json.hpp>
#include <optional>
#include <set>
#include <string_view>
#include <vector>

#include "SimpleIni.h"
#include "autostart.h"
#include "platform/autostart_backend.h"
#include "rd_log.h"
#include <minirtc.h>

#ifdef _WIN32
#include "platform/windows/runtime_daemon.h"
#include "platform/windows/service/autostart_control.h"
#endif

#ifdef __APPLE__
#include "platform/macos/runtime_daemon.h"
#endif

#if defined(__linux__) && !defined(__OHOS__)
#include "platform/linux/runtime_daemon.h"
#endif

namespace crossdesk {

struct ConfigCenter::IniStorage : CSimpleIniA {
  SlintBackendPreference slint_backend = SlintBackendPreference::automatic;
  std::vector<StartingBitrateCorrection> invalid_start_bitrates;
  std::set<std::string> clipboard_disabled_devices;
  nlohmann::json stream_window_sizes = nlohmann::json::object();
};

namespace {

std::optional<ConfigCenter::VIDEO_ENCODE_FORMAT> VideoFormatFromSetting(long value) {
  using Format = ConfigCenter::VIDEO_ENCODE_FORMAT;
  switch (value) {
    case 0:  // Combined H.264/H.265 in the previous release.
    case static_cast<long>(Format::H265):
      return Format::H265;
    case static_cast<long>(Format::H264):
      return Format::H264;
    case static_cast<long>(Format::AV1):
      return Format::AV1;
    default:
      return std::nullopt;
  }
}

bool IsValidTurnModeValue(long value) {
  return value >= static_cast<long>(ConfigCenter::TURN_MODE::DISABLED) &&
         value <= static_cast<long>(ConfigCenter::TURN_MODE::FORCE_TCP);
}

bool ValidStreamWindowSize(std::int64_t width, std::int64_t height) {
  return width >= 640 && height >= 360 && width <= 32768 && height <= 32768;
}

bool IsValidInputSensitivity(std::int64_t percent) {
  return percent >= 10 && percent <= 500;
}

int ReadStartingBitrate(const CSimpleIniA& ini, const char* section,
                        const char* key, int fallback,
                        std::vector<ConfigCenter::StartingBitrateCorrection>* invalid = nullptr) {
  const char* value = ini.GetValue(section, key, nullptr);
  if (!value) return fallback;
  const char* end = value + std::strlen(value);
  int bps = 0;
  const auto parsed = std::from_chars(value, end, bps);
  if (parsed.ec != std::errc{} || parsed.ptr != end ||
      bps < 300'000 || bps > 20'000'000) {
    if (invalid) {
      // Keep a short printable value for the notice. Malformed text and long
      // input still identify the affected key without breaking the layout.
      const bool printable = end - value <= 24 &&
          std::all_of(value, end, [](unsigned char ch) { return ch >= 32 && ch <= 126; });
      invalid->push_back({key, printable ? std::string(value, end) : std::string{}, fallback});
    }
    LOG_WARN("Invalid {} configuration, using {} bps", key, fallback);
    return fallback;
  }
  return bps;
}

}  // namespace

ConfigCenter::ConfigCenter(const std::string& config_path, LoadMode mode)
    : config_path_(config_path), ini_(std::make_unique<IniStorage>()) {
  ini_->SetUnicode(true);
  Load(mode);
}

ConfigCenter::~ConfigCenter() {}

ConfigCenter::LANGUAGE ConfigCenter::LanguageFromSetting(long value) {
  if (value == kSystemLanguageSetting) return LANGUAGE::SYSTEM;
  if (value < 0 || value > static_cast<long>(LANGUAGE::SYSTEM)) return LANGUAGE::ENGLISH;
  return static_cast<LANGUAGE>(value > kSystemLanguageSetting ? value - 1 : value);
}

int ConfigCenter::LanguageSettingValue(LANGUAGE language) {
  if (language == LANGUAGE::SYSTEM) return kSystemLanguageSetting;
  const int index = static_cast<int>(language);
  return index >= kSystemLanguageSetting ? index + 1 : index;
}

std::vector<ConfigCenter::StartingBitrateCorrection> ConfigCenter::TakeInvalidStartingBitrates() {
  return std::exchange(ini_->invalid_start_bitrates, {});
}

int ConfigCenter::Load(LoadMode mode) {
  ini_->invalid_start_bitrates.clear();
  SI_Error rc = ini_->LoadFile(config_path_.c_str());
  if (rc < 0) {
    std::error_code error;
    if (std::filesystem::exists(config_path_, error) || error) {
      // An unreadable existing configuration must not silently disable access
      // restrictions or overwrite the user's settings with default values.
      trusted_devices_only_.store(true);
      ip_direct_only_.store(true);
      clipboard_sync_enabled_.store(false);
      LOG_ERROR("Cannot read existing configuration; disabling ID connections and clipboard sync and restricting LAN access");
      return -1;
    }
    if (mode == LoadMode::RepairFile) Save();
    return -1;
  }

  const std::string_view backend = ini_->GetValue(section_, "slint_backend", "auto");
  const auto selected = std::find(kSlintBackendNames.begin(), kSlintBackendNames.end(), backend);
  ini_->slint_backend = selected == kSlintBackendNames.end()
      ? SlintBackendPreference::automatic
      : static_cast<SlintBackendPreference>(selected - kSlintBackendNames.begin());

  bool persist_config_migration = false;
  // Hardware codecs are always preferred, with software fallback in MiniRTC.
  persist_config_migration |= ini_->Delete(section_, "hardware_video_codec");
  // These options now belong only to the active remote connection. Discard
  // legacy local defaults so they cannot affect this host or new connections.
  persist_config_migration |= ini_->Delete(section_, "video_quality");
  persist_config_migration |= ini_->Delete(section_, "video_frame_rate");
  persist_config_migration |= ini_->Delete(section_, "video_adaptation_policy");
  persist_config_migration |= ini_->Delete(section_, "video_content_type");
  persist_config_migration |= ini_->Delete(section_, "screen_content");
  persist_config_migration |=
      ini_->Delete(section_, "enable_desktop_quality_optimization");
  persist_config_migration |=
      ini_->Delete(section_, "enable_minimize_to_tray");
  persist_config_migration |= ini_->Delete(section_, "silent_autostart");
  // The legacy global flag carries no release identity.
  persist_config_migration |=
      ini_->Delete(section_, "sponsorship_prompt_dismissed");

  language_ = LanguageFromSetting(
      ini_->GetLongValue(section_, "language", LanguageSettingValue(language_)));

  // LAN-only build: direct IP is the only connection mode.
  enable_ip_direct_ = true;
  ip_direct_only_ = true;
  connection_mode_ = CONNECTION_MODE::DIRECT_IP;

  // Windows selects the capture backend automatically; discard old forced choices.
  persist_config_migration |= ini_->Delete(section_, "screen_capture_method");

  desktop_realtime_rate_control_.store(ini_->GetBoolValue(
      section_, "desktop_realtime_rate_control", ini_->GetBoolValue(section_, "nvenc_single_pass", true)));
  if (ini_->Delete(section_, "nvenc_single_pass")) {
    ini_->SetBoolValue(section_, "desktop_realtime_rate_control", desktop_realtime_rate_control_.load());
    persist_config_migration = true;
  }
  const long codec = ini_->GetLongValue(section_, "video_encode_format", 0);
  video_encode_format_ = VideoFormatFromSetting(codec).value_or(VIDEO_ENCODE_FORMAT::H265);
  if (codec != static_cast<long>(video_encode_format_)) {
    ini_->SetLongValue(section_, "video_encode_format", static_cast<long>(video_encode_format_));
    persist_config_migration = true;
  }

  // Relay is not supported. Discard any saved TURN mode.
  turn_mode_ = TURN_MODE::DISABLED;
  if (ini_->GetLongValue(section_, "turn_mode", 0) != 0 ||
      ini_->GetBoolValue(section_, "enable_turn", false)) {
    ini_->SetLongValue(section_, "turn_mode", 0);
    ini_->SetBoolValue(section_, "enable_turn", false);
    persist_config_migration = true;
  }
  // Migrate the former user switch. Keep true in the file for older builds,
  // while the current application always requests encrypted native media.
  if (!ini_->GetBoolValue(section_, "enable_srtp", false)) {
    ini_->SetBoolValue(section_, "enable_srtp", true);
    persist_config_migration = true;
  }
  direct_start_bitrate_bps_ = ReadStartingBitrate(
      *ini_, section_, "direct_start_bitrate_bps", kDefaultDirectStartBitrateBps,
      &ini_->invalid_start_bitrates);
  relay_start_bitrate_bps_ = ReadStartingBitrate(
      *ini_, section_, "relay_start_bitrate_bps", kDefaultRelayStartBitrateBps,
      &ini_->invalid_start_bitrates);
  disable_receiver_padding_probing_ = ini_->GetBoolValue(
      section_, "disable_receiver_padding_probing",
      kDefaultDisableReceiverPaddingProbing);
  if (!ini_->GetValue(section_, "disable_receiver_padding_probing", nullptr)) {
    ini_->SetBoolValue(section_, "disable_receiver_padding_probing",
                      disable_receiver_padding_probing_);
    persist_config_migration = true;
  }
  // Populate old configurations and repair invalid values so the file shows
  // the estimates that will actually be used for subsequent connections.
  for (const auto& entry :
       {std::make_pair("direct_start_bitrate_bps", direct_start_bitrate_bps_),
        std::make_pair("relay_start_bitrate_bps", relay_start_bitrate_bps_)}) {
    if (std::to_string(entry.second) != ini_->GetValue(section_, entry.first, "")) {
      ini_->SetLongValue(section_, entry.first, entry.second);
      persist_config_migration = true;
    }
  }
  // Self-hosted signaling, HTTP proxy and server endpoints are not supported.
  enable_self_hosted_ = false;
  signaling_proxy_.clear();
  signaling_proxy_valid_ = true;
  signal_server_host_.clear();
  signal_server_port_ = 0;
  persist_config_migration |= ini_->Delete(section_, "enable_self_hosted");
  persist_config_migration |= ini_->Delete(section_, "signaling_proxy");
  persist_config_migration |= ini_->Delete(section_, "signal_server_host");
  persist_config_migration |= ini_->Delete(section_, "signal_server_port");
  enable_autostart_ =
      ini_->GetBoolValue(section_, "enable_autostart", enable_autostart_);
  enable_daemon_ = ini_->GetBoolValue(section_, "enable_daemon", enable_daemon_);
  tailscale_enabled_.store(
      ini_->GetBoolValue(section_, "tailscale_enabled", false));
  {
    std::lock_guard<std::mutex> lock(tailscale_mutex_);
    tailscale_hostname_ = ini_->GetValue(section_, "tailscale_hostname", "");
    tailscale_control_url_ =
        ini_->GetValue(section_, "tailscale_control_url", "");
    // Auth keys are credentials: keep them in a user-only private file rather
    // than config.ini. Migrate a legacy inline value if present.
    std::string auth_key;
    try {
      const auto directory =
          std::filesystem::path(config_path_).parent_path() / "tailscale";
      const auto key_path = directory / "authkey";
      if (std::filesystem::exists(key_path))
        auth_key = private_file::Read(key_path);
      if (auth_key.empty()) {
        const char* legacy = ini_->GetValue(section_, "tailscale_auth_key", "");
        if (legacy && *legacy) {
          auth_key = legacy;
          private_file::EnsureDirectory(directory);
          private_file::Write(key_path, auth_key);
          ini_->Delete(section_, "tailscale_auth_key");
          persist_config_migration = true;
        }
      }
    } catch (const std::exception& error) {
      LOG_WARN("Cannot read Tailscale auth key: {}", error.what());
    }
    tailscale_auth_key_ = auth_key;
  }
  enable_privacy_screen_.store(
      ini_->GetBoolValue(section_, "enable_privacy_screen", false));
  privacy_local_unlock_allowed_.store(
      ini_->GetBoolValue(section_, "privacy_local_unlock_allowed", true));
#ifdef __APPLE__
  auto_virtual_display_.store(ini_->GetBoolValue(section_, "auto_virtual_display", true));
  macos_immersive_fullscreen_.store(ini_->GetBoolValue(section_, "macos_immersive_fullscreen", true));
#endif
  // Older versions allowed both switches to be set. Display-off took precedence.
  // Preserve the saved mode even if it is unavailable on this architecture.
  // Switching to physical display-off requires the user's explicit selection.
  auto privacy_mode = kPrivacyScreenModes[0];
  if (ini_->GetBoolValue(section_, "privacy_display_off", false))
    privacy_mode = PrivacyScreenMode::display_off;
  else if (ini_->GetBoolValue(section_, "privacy_black_screen", false))
    privacy_mode = PrivacyScreenMode::black;
  privacy_screen_mode_.store(privacy_mode);
  mute_local_audio_.store(ini_->GetBoolValue(section_, "mute_local_audio", false));
  lock_on_disconnect_.store(
      ini_->GetBoolValue(section_, "lock_on_disconnect", false));
  trusted_devices_only_.store(
      ini_->GetValue(section_, "trusted_devices_only", nullptr) != nullptr &&
      ini_->GetBoolValue(section_, "trusted_devices_only", true));
  save_remote_previews_.store(
      ini_->GetBoolValue(section_, "save_remote_previews", true));
  pause_video_when_minimized_.store(
      ini_->GetBoolValue(section_, "pause_video_when_minimized", true));
  use_remote_cursor_.store(ini_->GetBoolValue(section_, "use_remote_cursor", true));
  clipboard_sync_enabled_.store(ini_->GetBoolValue(section_, "clipboard_sync_enabled", true));
  ini_->clipboard_disabled_devices.clear();
  const auto disabled_devices = nlohmann::json::parse(
      ini_->GetValue(section_, "clipboard_disabled_devices", "[]"), nullptr, false);
  if (disabled_devices.is_array()) {
    for (const auto& device : disabled_devices)
      if (device.is_string()) ini_->clipboard_disabled_devices.insert(device.get<std::string>());
  }
  swap_macos_ctrl_cmd_.store(
      ini_->GetBoolValue(section_, "swap_macos_ctrl_cmd", false));
  auto read_sensitivity = [&](const char* key) {
    const long percent = ini_->GetLongValue(section_, key, 100);
    return IsValidInputSensitivity(percent) ? static_cast<int>(percent) : 100;
  };
  mouse_sensitivity_percent_ = read_sensitivity("mouse_sensitivity_percent");
  legacy_wheel_sensitivity_percent_ = read_sensitivity("wheel_sensitivity_percent");
  const auto devices = nlohmann::json::parse(
      ini_->GetValue(section_, "device_wheel_sensitivity", "{}"), nullptr, false);
  device_wheel_sensitivity_.clear();
  if (devices.is_object()) {
    for (const auto& [device, value] : devices.items()) {
      if (!device.empty() && value.is_number_integer() &&
          IsValidInputSensitivity(value.get<std::int64_t>()))
        device_wheel_sensitivity_.emplace(device, value.get<int>());
    }
  }
  auto sizes = nlohmann::json::parse(
      ini_->GetValue(section_, "device_stream_window_sizes", "{}"), nullptr, false);
  ini_->stream_window_sizes = sizes.is_object() ? std::move(sizes) : nlohmann::json::object();
  portable_service_prompt_suppressed_ =
      ini_->GetBoolValue(section_, "portable_service_prompt_suppressed",
                        portable_service_prompt_suppressed_);
  last_presented_release_ = ini_->GetValue(
      section_, "last_presented_release",
      ini_->GetValue(section_, "sponsorship_prompt_dismissed_version", ""));

  const char* file_transfer_save_path_value =
      ini_->GetValue(section_, "file_transfer_save_path", nullptr);
  if (file_transfer_save_path_value != nullptr &&
      strlen(file_transfer_save_path_value) > 0) {
    file_transfer_save_path_ = file_transfer_save_path_value;
  } else {
    file_transfer_save_path_ = "";
  }

  if (mode == LoadMode::RepairFile && persist_config_migration && CommitIni() < 0) {
    return -1;
  }

  return 0;
}

namespace {
int CommitIniFile(const CSimpleIniA& ini, const std::string& path, bool warn_only) {
  // Write beside the destination and rename only after a complete save. A
  // failed write must not truncate the last usable configuration.
  const auto log_failure = [warn_only](const std::string& message) {
    if (warn_only) LOG_WARN("{}", message);
    else LOG_ERROR("{}", message);
  };
  static std::atomic<unsigned long> sequence{0};
  const std::string temporary = path + ".tmp-" +
      std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) +
      "-" + std::to_string(sequence++);
  std::error_code error;
  if (ini.SaveFile(temporary.c_str()) < 0) {
    log_failure("Failed to write configuration: " + path);
    std::filesystem::remove(temporary, error);
    return -1;
  }
  const auto previous = std::filesystem::status(path, error);
  if (!error && std::filesystem::is_regular_file(previous)) {
    std::filesystem::permissions(temporary, previous.permissions(), error);
    if (error) {
      log_failure("Failed to preserve configuration permissions: " + error.message());
      std::filesystem::remove(temporary, error);
      return -1;
    }
  }
  std::filesystem::rename(temporary, path, error);
  if (!error) return 0;
  log_failure("Failed to replace configuration " + path + ": " + error.message());
  std::filesystem::remove(temporary, error);
  return -1;
}
}  // namespace

int ConfigCenter::CommitIni(bool warn_only) {
  return CommitIniFile(*ini_, config_path_, warn_only);
}

int ConfigCenter::StoreValues(
    std::initializer_list<std::pair<const char*, std::string>> values) {
  std::vector<std::pair<const char*, std::optional<std::string>>> previous;
  for (const auto& value : values) {
    const char* old = ini_->GetValue(section_, value.first, nullptr);
    previous.emplace_back(value.first, old ? std::optional<std::string>(old) : std::nullopt);
    ini_->SetValue(section_, value.first, value.second.c_str());
  }
  if (CommitIni() == 0) return 0;
  for (const auto& value : previous) {
    if (value.second) ini_->SetValue(section_, value.first, value.second->c_str());
    else ini_->Delete(section_, value.first);
  }
  return -1;
}

int ConfigCenter::Save() {
  ini_->SetValue(section_, "slint_backend", SlintBackendName(GetSlintBackend()));
  ini_->SetLongValue(section_, "language", LanguageSettingValue(language_));
  ini_->SetValue(section_, "connection_mode", "ip");
  ini_->SetBoolValue(section_, "enable_ip_direct", true);
  ini_->SetBoolValue(section_, "ip_direct_only", true);
  ini_->SetBoolValue(section_, "desktop_realtime_rate_control", desktop_realtime_rate_control_.load());
  ini_->SetLongValue(section_, "video_encode_format",
                    static_cast<long>(video_encode_format_));
  ini_->SetLongValue(section_, "turn_mode", 0);
  ini_->SetLongValue(section_, "direct_start_bitrate_bps", direct_start_bitrate_bps_);
  ini_->SetLongValue(section_, "relay_start_bitrate_bps", relay_start_bitrate_bps_);
  ini_->SetBoolValue(section_, "disable_receiver_padding_probing",
                    disable_receiver_padding_probing_);
  ini_->SetBoolValue(section_, "enable_turn", false);
  ini_->SetBoolValue(section_, "enable_srtp", true);
  ini_->SetBoolValue(section_, "enable_self_hosted", false);
  ini_->Delete(section_, "signaling_proxy");
  ini_->Delete(section_, "signal_server_host");
  ini_->Delete(section_, "signal_server_port");

  ini_->SetBoolValue(section_, "enable_autostart", enable_autostart_);
  ini_->SetBoolValue(section_, "enable_daemon", enable_daemon_);
  ini_->SetBoolValue(section_, "enable_privacy_screen",
                    enable_privacy_screen_.load());
  ini_->SetBoolValue(section_, "privacy_local_unlock_allowed",
                    privacy_local_unlock_allowed_.load());
#ifdef __APPLE__
  ini_->SetBoolValue(section_, "auto_virtual_display", auto_virtual_display_.load());
  ini_->SetBoolValue(section_, "macos_immersive_fullscreen", macos_immersive_fullscreen_.load());
#endif
  const auto privacy_mode = GetPrivacyScreenMode();
  ini_->SetBoolValue(section_, "privacy_black_screen", privacy_mode == PrivacyScreenMode::black);
  ini_->SetBoolValue(section_, "privacy_display_off", privacy_mode == PrivacyScreenMode::display_off);
  ini_->SetBoolValue(section_, "mute_local_audio", mute_local_audio_.load());
  ini_->SetBoolValue(section_, "lock_on_disconnect", lock_on_disconnect_.load());
  ini_->SetBoolValue(section_, "trusted_devices_only", trusted_devices_only_.load());
  ini_->SetBoolValue(section_, "save_remote_previews",
                    save_remote_previews_.load());
  ini_->SetBoolValue(section_, "pause_video_when_minimized",
                    pause_video_when_minimized_.load());
  ini_->SetBoolValue(section_, "use_remote_cursor", use_remote_cursor_.load());
  ini_->SetBoolValue(section_, "clipboard_sync_enabled", clipboard_sync_enabled_.load());
  ini_->SetBoolValue(section_, "swap_macos_ctrl_cmd",
                    swap_macos_ctrl_cmd_.load());
  ini_->SetLongValue(section_, "mouse_sensitivity_percent", GetMouseSensitivityPercent());
  ini_->SetBoolValue(section_, "portable_service_prompt_suppressed",
                    portable_service_prompt_suppressed_);
  ini_->SetValue(section_, "last_presented_release",
                last_presented_release_.c_str());

  ini_->SetValue(section_, "file_transfer_save_path",
                file_transfer_save_path_.c_str());
  {
    std::lock_guard<std::mutex> lock(tailscale_mutex_);
    ini_->SetBoolValue(section_, "tailscale_enabled", tailscale_enabled_.load());
    ini_->SetValue(section_, "tailscale_hostname", tailscale_hostname_.c_str());
    ini_->Delete(section_, "tailscale_auth_key");
    ini_->SetValue(section_, "tailscale_control_url",
                  tailscale_control_url_.c_str());
  }

  SI_Error rc = CommitIni();
  if (rc < 0) {
    return -1;
  }

  return 0;
}

std::string ConfigCenter::ExportSharedHostConfig(std::optional<bool>,
                                                 std::optional<bool>) const {
  CSimpleIniA host;
  host.SetUnicode(true);
  host.SetLongValue(section_, "shared_identity_config_version", 1);
  host.SetBoolValue(section_, "enable_self_hosted", false);
  host.SetValue(section_, "signaling_proxy", "");
  host.SetValue(section_, "signal_server_host", "");
  host.SetLongValue(section_, "signal_server_port", 0);
  host.SetLongValue(section_, "turn_mode", 0);
  host.SetLongValue(section_, "direct_start_bitrate_bps", direct_start_bitrate_bps_);
  host.SetLongValue(section_, "relay_start_bitrate_bps", relay_start_bitrate_bps_);
  host.SetBoolValue(section_, "disable_receiver_padding_probing",
                    disable_receiver_padding_probing_);
  const bool realtime_rc = desktop_realtime_rate_control_.load();
  host.SetBoolValue(section_, "desktop_realtime_rate_control", realtime_rc);
  // Older persistent hosts still read the NVIDIA-only spelling.
  host.SetBoolValue(section_, "nvenc_single_pass", realtime_rc);
  host.SetLongValue(section_, "video_encode_format", static_cast<long>(video_encode_format_));
  host.SetBoolValue(section_, "trusted_devices_only", trusted_devices_only_.load());
  host.SetBoolValue(section_, "lock_on_disconnect", lock_on_disconnect_.load());
  host.SetBoolValue(section_, "enable_privacy_screen", false);
  host.SetBoolValue(section_, "save_remote_previews", false);
  host.SetBoolValue(section_, "enable_ip_direct", true);
  host.SetBoolValue(section_, "shared_lan_policy", true);
  host.SetBoolValue(section_, "ip_direct_only", true);
  std::string contents;
  host.Save(contents);
  return contents;
}

int ConfigCenter::ApplySharedHostConfig(const std::string& contents, bool* save_failed,
                                        bool, bool) {
  if (save_failed) *save_failed = false;
  CSimpleIniA host;
  host.SetUnicode(true);
  if (host.LoadData(contents.c_str(), contents.size()) < 0 ||
      host.GetLongValue(section_, "shared_identity_config_version", 0) != 1) return -1;
  // LAN-only build: ignore connection fields from older host snapshots.
  const long turn = 0;
  const bool realtime_rc = host.GetBoolValue(section_, "desktop_realtime_rate_control",
      host.GetBoolValue(section_, "nvenc_single_pass", desktop_realtime_rate_control_.load()));
  const auto format = VideoFormatFromSetting(host.GetLongValue(
      section_, "video_encode_format", static_cast<long>(video_encode_format_)));
  const int direct_bps = ReadStartingBitrate(
      host, section_, "direct_start_bitrate_bps", kDefaultDirectStartBitrateBps);
  const int relay_bps = ReadStartingBitrate(
      host, section_, "relay_start_bitrate_bps", kDefaultRelayStartBitrateBps);
  const bool disable_receiver_padding_probing = host.GetBoolValue(
      section_, "disable_receiver_padding_probing",
      kDefaultDisableReceiverPaddingProbing);
  const bool trusted = host.GetBoolValue(section_, "trusted_devices_only", false);
  const bool lock = host.GetBoolValue(section_, "lock_on_disconnect", lock_on_disconnect_.load());
  if (!IsValidTurnModeValue(turn) || !format) return -1;
  if (StoreValues({{"enable_ip_direct", "true"},
                   {"ip_direct_only", "true"},
                   {"enable_self_hosted", "false"},
                   {"signaling_proxy", ""},
                   {"signal_server_host", ""}, {"signal_server_port", "0"},
                   {"turn_mode", "0"}, {"video_encode_format", std::to_string(static_cast<int>(*format))},
                   {"desktop_realtime_rate_control", realtime_rc ? "true" : "false"},
                   {"direct_start_bitrate_bps", std::to_string(direct_bps)},
                   {"relay_start_bitrate_bps", std::to_string(relay_bps)},
                   {"disable_receiver_padding_probing",
                    disable_receiver_padding_probing ? "true" : "false"},
                   {"trusted_devices_only", trusted ? "true" : "false"},
                   {"lock_on_disconnect", lock ? "true" : "false"}}) != 0) {
    if (save_failed) *save_failed = true;
    return -1;
  }
  ip_direct_only_ = true;
  enable_ip_direct_ = true;
  connection_mode_ = CONNECTION_MODE::DIRECT_IP;
  enable_self_hosted_ = false;
  signaling_proxy_.clear();
  signaling_proxy_valid_ = true;
  signal_server_host_.clear();
  signal_server_port_ = 0;
  turn_mode_ = TURN_MODE::DISABLED;
  direct_start_bitrate_bps_ = direct_bps;
  relay_start_bitrate_bps_ = relay_bps;
  disable_receiver_padding_probing_ = disable_receiver_padding_probing;
  desktop_realtime_rate_control_.store(realtime_rc);
  video_encode_format_ = *format;
  trusted_devices_only_.store(trusted);
  lock_on_disconnect_.store(lock);
  return 0;
}

// setters

int ConfigCenter::SetSlintBackend(SlintBackendPreference backend) {
  if (static_cast<unsigned>(backend) >= kSlintBackendNames.size()) return -1;
  if (backend == GetSlintBackend()) return 0;
  if (StoreValues({{"slint_backend", SlintBackendName(backend)}}) != 0) return -1;
  ini_->slint_backend = backend;
  return 0;
}

int ConfigCenter::SetLanguage(LANGUAGE language) {
  const int value = static_cast<int>(language);
  if (value < 0 || value > static_cast<int>(LANGUAGE::SYSTEM)) return -1;
  if (StoreValues({{"language", std::to_string(LanguageSettingValue(language))}}) != 0) return -1;
  language_ = language;
  return 0;
}

int ConfigCenter::SetConnectionMode(CONNECTION_MODE mode) {
  // LAN-only build: ID mode is not available.
  if (mode != CONNECTION_MODE::DIRECT_IP) return -1;
  if (connection_mode_ == CONNECTION_MODE::DIRECT_IP && ip_direct_only_ &&
      enable_ip_direct_) return 0;
  if (StoreValues({{"connection_mode", "ip"},
                   {"ip_direct_only", "true"},
                   {"enable_ip_direct", "true"}}) != 0) return -1;
  connection_mode_ = CONNECTION_MODE::DIRECT_IP;
  ip_direct_only_ = true;
  enable_ip_direct_ = true;
  return 0;
}

int ConfigCenter::SetNetworkAccess(bool, bool) {
  // LAN-only build: keep direct IP available and forbid every other mode.
  if (enable_ip_direct_ && ip_direct_only_ &&
      connection_mode_ == CONNECTION_MODE::DIRECT_IP) return 0;
  if (StoreValues({{"enable_ip_direct", "true"},
                   {"ip_direct_only", "true"},
                   {"connection_mode", "ip"}}) != 0) return -1;
  enable_ip_direct_ = true;
  ip_direct_only_ = true;
  connection_mode_ = CONNECTION_MODE::DIRECT_IP;
  return 0;
}

int ConfigCenter::MirrorHostIpPolicy(bool, std::optional<bool>) {
  // LAN-only build: ignore host policy snapshots that try to re-enable ID.
  UsePersistedHostIpPolicy(true);
  if (ini_->GetBoolValue(section_, "ip_direct_only", false) &&
      ini_->GetBoolValue(section_, "enable_ip_direct", true)) return 0;
  return StoreValues({{"ip_direct_only", "true"},
                      {"enable_ip_direct", "true"}});
}

int ConfigCenter::SetDesktopRealtimeRateControl(bool enabled) {
  if (desktop_realtime_rate_control_.load() == enabled) return 0;
  if (StoreValues({{"desktop_realtime_rate_control", enabled ? "true" : "false"}}) != 0) return -1;
  desktop_realtime_rate_control_.store(enabled);
  return 0;
}

int ConfigCenter::SetVideoEncodeFormat(VIDEO_ENCODE_FORMAT format) {
  if (std::find(kVideoEncodeFormats.begin(), kVideoEncodeFormats.end(), format) ==
      kVideoEncodeFormats.end()) return -1;
  if (StoreValues({{"video_encode_format", std::to_string(static_cast<int>(format))}}) != 0) return -1;
  video_encode_format_ = format;
  return 0;
}

int ConfigCenter::SetTurnMode(TURN_MODE mode) {
  // Relay is not supported in this build.
  if (mode != TURN_MODE::DISABLED) return -1;
  turn_mode_ = TURN_MODE::DISABLED;
  return 0;
}

int ConfigCenter::SetForceRelay(bool force_relay) {
  if (force_relay) return -1;
  turn_mode_ = TURN_MODE::DISABLED;
  return 0;
}

std::optional<std::string> ConfigCenter::NormalizeSignalingProxy(const std::string& proxy) {
  char url[MiniRtcSignalingProxyCapacity];
  if (MiniRtcNormalizeSignalingProxy(proxy.data(), proxy.size(), url, sizeof(url)) != 0)
    return std::nullopt;
  return std::string(url);
}

int ConfigCenter::SetSignalingProxy(const std::string& proxy) {
  // HTTP signaling proxy is not supported in this build.
  if (!proxy.empty()) return -1;
  signaling_proxy_.clear();
  signaling_proxy_valid_ = true;
  return 0;
}

int ConfigCenter::SetServerHost(const std::string&) {
  // Self-hosted signaling is not supported in this build.
  return -1;
}

int ConfigCenter::SetServerEndpoint(const std::string&, int) {
  return -1;
}

int ConfigCenter::SetServerPort(int) { return -1; }

int ConfigCenter::SetSelfHosted(bool enabled) {
  if (enabled) return -1;
  enable_self_hosted_ = false;
  return 0;
}

#if defined(__APPLE__) || (defined(__linux__) && !defined(__OHOS__))
namespace {
bool LegacyAutostartEnabled(const CSimpleIniA& ini) {
  return ini.GetBoolValue("Settings", "enable_autostart", false) &&
         !ini.GetBoolValue("Settings", "autostart_tray_migrated", false);
}

bool MigrateLoginEntry(bool restore_missing) {
  return platform::MigrateLegacyAutostart("CrossDesk") &&
         (!restore_missing || IsAutostartEnabled("CrossDesk") || EnableAutostart("CrossDesk"));
}
}  // namespace

bool ConfigCenter::MigrateAutostart() {
  const bool restore = LegacyAutostartEnabled(*ini_);
  if (!MigrateLoginEntry(restore)) return false;
  // Record success once, so later removals in the system startup manager stick.
  return !restore || StoreValues({{"autostart_tray_migrated", "true"}}) == 0;
}

bool ConfigCenter::MigrateAutostartFromFile(const std::string& config_path,
                                           bool client_running) {
  CSimpleIniA ini;
  ini.SetUnicode(true);
  if (ini.LoadFile(config_path.c_str()) < 0) return false;
  const bool restore = LegacyAutostartEnabled(ini);
  if (!MigrateLoginEntry(restore)) return false;
  // A running client owns this file. Otherwise only mark the login migration;
  // unrelated settings must reach the GUI exactly as the user entered them.
  if (client_running || !restore) return true;
  ini.SetBoolValue("Settings", "autostart_tray_migrated", true);
  return CommitIniFile(ini, config_path, false) == 0;
}
#endif

#ifdef _WIN32
int ConfigCenter::SetAutostart(bool enabled, std::string& error,
                               const std::function<bool(std::string&)>& attach_gui) {
  error.clear();
  // System registration determines success; INI only mirrors the last
  // successfully applied preference. Unsupported builds never touch services.
  if (!SupportsServiceAutostart()) {
    if (enabled) {
      error = "Unattended startup requires the installed Release build";
      return -1;
    }
  } else if (attach_gui || !ServiceAutostartMatches(enabled)) {
    if (!SetServiceAutostart(enabled, error, attach_gui)) {
      LOG_ERROR("Cannot configure autostart: {}", error);
      return -1;
    }
  }
  enable_autostart_ = enabled;
  ini_->SetBoolValue(section_, "enable_autostart", enabled);
  // Keep both in-memory copies even if the file is temporarily unwritable,
  // so a later settings save can persist them. Never roll back the service.
  CommitIni(true);
  return 0;
}
#endif

int ConfigCenter::SetAutostart(bool enabled) {
#ifdef _WIN32
  std::string error;
  return SetAutostart(enabled, error);
#else
  const bool previous = IsAutostartEnabled("CrossDesk");
  const auto configure = [](bool value) {
    return value ? EnableAutostart("CrossDesk") : DisableAutostart("CrossDesk");
  };
#if defined(__APPLE__) || (defined(__linux__) && !defined(__OHOS__))
  if (enabled && previous && !platform::MigrateLegacyAutostart("CrossDesk")) {
    LOG_ERROR("Failed to migrate the existing autostart entry");
    return -1;
  }
#endif
  if (enabled != previous && !configure(enabled)) {
    LOG_ERROR("Cannot configure autostart");
    return -1;
  }
  if (StoreValues({{"enable_autostart", enabled ? "true" : "false"},
                   {"autostart_tray_migrated", "true"}}) != 0) {
    if (enabled != previous && !configure(previous))
      LOG_ERROR("Cannot restore autostart");
    return -1;
  }
  enable_autostart_ = enabled;
  return 0;
#endif
}

int ConfigCenter::SetDaemon(bool enabled) {
#if defined(_WIN32) || defined(__APPLE__) || (defined(__linux__) && !defined(__OHOS__))
  const bool previous = enable_daemon_;
#endif
  if (StoreValues({{"enable_daemon", enabled ? "true" : "false"}}) != 0) return -1;
  enable_daemon_ = enabled;
#if defined(_WIN32) || defined(__APPLE__) || (defined(__linux__) && !defined(__OHOS__))
  std::string error;
#ifdef _WIN32
  auto& daemon = platform::WindowsRuntimeDaemon::Instance();
#elif defined(__APPLE__)
  auto& daemon = platform::MacRuntimeDaemon::Instance();
#else
  auto& daemon = platform::LinuxRuntimeDaemon::Instance();
#endif
  if (!daemon.SetEnabled(enabled, error)) {
    LOG_ERROR("Cannot apply daemon setting: {}", error);
    if (StoreValues({{"enable_daemon", previous ? "true" : "false"}}) == 0) {
      enable_daemon_ = previous;
    } else {
      LOG_ERROR("Cannot restore daemon preference after startup failure");
    }
    return -1;
  }
#endif
  return 0;
}

int ConfigCenter::SetPrivacyScreen(bool enable_privacy_screen) {
  const bool previous = enable_privacy_screen_.load();
  if (previous == enable_privacy_screen) return 0;
  ini_->SetBoolValue(section_, "enable_privacy_screen", enable_privacy_screen);
  if (CommitIni() < 0) {
    ini_->SetBoolValue(section_, "enable_privacy_screen", previous);
    LOG_ERROR("Failed to save automatic privacy screen preference");
    return -1;
  }
  // RTC callbacks read only the value committed by the settings thread.
  enable_privacy_screen_.store(enable_privacy_screen);
  LOG_INFO("Privacy screen on incoming connection: {}", enable_privacy_screen);
  return 0;
}

int ConfigCenter::SetPrivacyLocalUnlock(bool allowed) {
  if (privacy_local_unlock_allowed_.load() == allowed) return 0;
  if (StoreValues({{"privacy_local_unlock_allowed", allowed ? "true" : "false"}}) != 0)
    return -1;
  privacy_local_unlock_allowed_.store(allowed);
  return 0;
}

bool ConfigCenter::IsPrivacyLocalUnlockAllowed() const {
  return privacy_local_unlock_allowed_.load();
}

#ifdef __APPLE__
int ConfigCenter::SetAutoVirtualDisplay(bool enabled) {
  if (auto_virtual_display_.load() == enabled) return 0;
  if (StoreValues({{"auto_virtual_display", enabled ? "true" : "false"}}) != 0) return -1;
  auto_virtual_display_.store(enabled);
  return 0;
}

int ConfigCenter::SetMacosImmersiveFullscreen(bool enabled) {
  if (macos_immersive_fullscreen_.load() == enabled) return 0;
  if (StoreValues({{"macos_immersive_fullscreen", enabled ? "true" : "false"}}) != 0) return -1;
  macos_immersive_fullscreen_.store(enabled);
  return 0;
}
#endif

int ConfigCenter::SetPrivacyScreenMode(PrivacyScreenMode mode) {
  if (GetPrivacyScreenMode() == mode) return 0;
  if (!IsPrivacyScreenModeSupported(mode)) return -1;
  if (StoreValues({{"privacy_black_screen", mode == PrivacyScreenMode::black ? "true" : "false"},
                   {"privacy_display_off", mode == PrivacyScreenMode::display_off ? "true" : "false"}}) != 0)
    return -1;
  privacy_screen_mode_.store(mode);
  return 0;
}

int ConfigCenter::SetTrustedDevicesOnly(bool enabled) {
  if (StoreValues({{"trusted_devices_only", enabled ? "true" : "false"}}) != 0) return -1;
  trusted_devices_only_.store(enabled);
  return 0;
}
bool ConfigCenter::IsTrustedDevicesOnly() const { return trusted_devices_only_.load(); }

int ConfigCenter::SetMuteLocalAudio(bool enabled) {
  if (mute_local_audio_.load() == enabled) return 0;
  if (StoreValues({{"mute_local_audio", enabled ? "true" : "false"}}) != 0) return -1;
  mute_local_audio_.store(enabled);
  return 0;
}

int ConfigCenter::SetLockOnDisconnect(bool enabled) {
  if (StoreValues({{"lock_on_disconnect", enabled ? "true" : "false"}}) != 0)
    return -1;
  lock_on_disconnect_.store(enabled);
  return 0;
}

bool ConfigCenter::IsLockOnDisconnect() const {
  return lock_on_disconnect_.load();
}

int ConfigCenter::SetSaveRemotePreviews(bool enabled) {
  if (StoreValues({{"save_remote_previews", enabled ? "true" : "false"}}) != 0) {
    return -1;
  }
  save_remote_previews_.store(enabled);
  return 0;
}

bool ConfigCenter::IsSaveRemotePreviews() const {
  return save_remote_previews_.load();
}

int ConfigCenter::SetPauseVideoWhenMinimized(bool enabled) {
  if (StoreValues({{"pause_video_when_minimized", enabled ? "true" : "false"}}) != 0) {
    return -1;
  }
  pause_video_when_minimized_.store(enabled);
  return 0;
}

bool ConfigCenter::IsPauseVideoWhenMinimized() const {
  return pause_video_when_minimized_.load();
}

int ConfigCenter::SetUseRemoteCursor(bool enabled) {
  if (UseRemoteCursor() == enabled) return 0;
  if (StoreValues({{"use_remote_cursor", enabled ? "true" : "false"}}) != 0) return -1;
  use_remote_cursor_.store(enabled);
  return 0;
}

int ConfigCenter::SetClipboardSyncEnabled(bool enabled) {
  if (IsClipboardSyncEnabled() == enabled) return 0;
  if (StoreValues({{"clipboard_sync_enabled", enabled ? "true" : "false"}}) != 0) return -1;
  clipboard_sync_enabled_.store(enabled);
  return 0;
}

bool ConfigCenter::IsDeviceClipboardSyncEnabled(const std::string& device) const {
  return ini_->clipboard_disabled_devices.count(device) == 0;
}

int ConfigCenter::SetDeviceClipboardSyncEnabled(const std::string& device, bool enabled) {
  if (device.empty()) return -1;
  if (enabled == IsDeviceClipboardSyncEnabled(device)) return 0;
  auto disabled = ini_->clipboard_disabled_devices;
  if (enabled) disabled.erase(device);
  else disabled.insert(device);
  if (StoreValues({{"clipboard_disabled_devices", nlohmann::json(disabled).dump()}}) != 0)
    return -1;
  ini_->clipboard_disabled_devices = std::move(disabled);
  return 0;
}

int ConfigCenter::SetSwapMacosCtrlCmd(bool enabled) {
  if (swap_macos_ctrl_cmd_.load() == enabled) return 0;
  if (StoreValues({{"swap_macos_ctrl_cmd", enabled ? "true" : "false"}}) != 0) {
    return -1;
  }
  swap_macos_ctrl_cmd_.store(enabled);
  return 0;
}

int ConfigCenter::GetWheelSensitivityPercent(const std::string& device) const {
  const auto found = device_wheel_sensitivity_.find(device);
  return found == device_wheel_sensitivity_.end() ? legacy_wheel_sensitivity_percent_
                                                 : found->second;
}

int ConfigCenter::SetInputSensitivity(const std::string& device,
                                     int mouse_percent, int wheel_percent) {
  if (device.empty() || !IsValidInputSensitivity(mouse_percent) ||
      !IsValidInputSensitivity(wheel_percent)) return -1;

  const auto mouse = std::make_pair("mouse_sensitivity_percent", std::to_string(mouse_percent));
  if (wheel_percent != GetWheelSensitivityPercent(device)) {
    auto devices = device_wheel_sensitivity_;
    devices[device] = wheel_percent;
    if (StoreValues({mouse, {"device_wheel_sensitivity", nlohmann::json(devices).dump()}}) != 0)
      return -1;
    device_wheel_sensitivity_ = std::move(devices);
  } else if (mouse_percent != GetMouseSensitivityPercent() && StoreValues({mouse}) != 0) {
    return -1;
  }
  mouse_sensitivity_percent_.store(mouse_percent);
  return 0;
}

std::optional<ConfigCenter::StreamWindowSize> ConfigCenter::GetStreamWindowSize(
    const std::string& device) const {
  const auto& sizes = ini_->stream_window_sizes;
  const auto it = sizes.find(device);
  if (it == sizes.end() || !it->is_array() || it->size() != 2 ||
      !(*it)[0].is_number_integer() || !(*it)[1].is_number_integer())
    return std::nullopt;
  const auto width = (*it)[0].get<std::int64_t>();
  const auto height = (*it)[1].get<std::int64_t>();
  if (!ValidStreamWindowSize(width, height)) return std::nullopt;
  return StreamWindowSize{static_cast<int>(width), static_cast<int>(height)};
}

int ConfigCenter::SetStreamWindowSize(const std::string& device, StreamWindowSize size) {
  if (device.empty() || !ValidStreamWindowSize(size.width, size.height)) return -1;
  if (GetStreamWindowSize(device) == size) return 0;
  auto sizes = ini_->stream_window_sizes;
  sizes[device] = {size.width, size.height};
  if (StoreValues({{"device_stream_window_sizes", sizes.dump()}}) != 0) return -1;
  ini_->stream_window_sizes = std::move(sizes);
  return 0;
}

int ConfigCenter::SetPortableServicePromptSuppressed(bool suppressed) {
  portable_service_prompt_suppressed_ = suppressed;
  ini_->SetBoolValue(section_, "portable_service_prompt_suppressed",
                    portable_service_prompt_suppressed_);
  SI_Error rc = CommitIni();
  if (rc < 0) {
    return -1;
  }

  return 0;
}

int ConfigCenter::SetLastPresentedRelease(const std::string& version) {
  if (version.empty() ||
      StoreValues({{"last_presented_release", version}}) != 0) {
    return -1;
  }
  last_presented_release_ = version;
  return 0;
}

// getters

SlintBackendPreference ConfigCenter::GetSlintBackend() const {
  return ini_->slint_backend;
}

ConfigCenter::LANGUAGE ConfigCenter::GetLanguage() const { return language_; }

ConfigCenter::CONNECTION_MODE ConfigCenter::GetConnectionMode() const {
  return CONNECTION_MODE::DIRECT_IP;
}

bool ConfigCenter::IsIpDirectEnabled() const { return true; }

ConfigCenter::VIDEO_ENCODE_FORMAT ConfigCenter::GetVideoEncodeFormat() const {
  return video_encode_format_;
}

int ConfigCenter::GetVideoEncodeFormatIndex() const {
  return static_cast<int>(std::find(kVideoEncodeFormats.begin(), kVideoEncodeFormats.end(),
                                    video_encode_format_) - kVideoEncodeFormats.begin());
}

MiniRtcVideoCodec ConfigCenter::GetPreferredVideoCodec() const {
  switch (video_encode_format_) {
    case VIDEO_ENCODE_FORMAT::H264: return MiniRtcVideoCodec::H264Only;
    case VIDEO_ENCODE_FORMAT::AV1: return MiniRtcVideoCodec::AV1;
    case VIDEO_ENCODE_FORMAT::H265: return MiniRtcVideoCodec::H265;
  }
  return MiniRtcVideoCodec::H265;
}

ConfigCenter::TURN_MODE ConfigCenter::GetTurnMode() const {
  return TURN_MODE::DISABLED;
}

int ConfigCenter::GetDirectStartBitrateBps() const {
  return direct_start_bitrate_bps_;
}

int ConfigCenter::GetRelayStartBitrateBps() const {
  return relay_start_bitrate_bps_;
}

bool ConfigCenter::IsReceiverPaddingProbingDisabled() const {
  return disable_receiver_padding_probing_;
}

bool ConfigCenter::IsForceRelay() const { return false; }

bool ConfigCenter::IsEnableSrtp() const { return true; }

std::string ConfigCenter::GetSignalServerHost() const { return {}; }

int ConfigCenter::GetSignalServerPort() const { return 0; }

bool ConfigCenter::IsSelfHosted() const { return false; }

bool ConfigCenter::HasIdServer() const { return false; }

bool ConfigCenter::IsEnableAutostart() const {
#ifdef _WIN32
  return IsServiceAutostartEnabled();
#elif defined(__linux__) && !defined(__OHOS__)
  // Uninstalling or desktop startup settings can remove the registration while
  // leaving config.ini intact. Report the actual entry, not the saved intent.
  return IsAutostartEnabled("CrossDesk");
#else
  return enable_autostart_;
#endif
}

bool ConfigCenter::IsEnableDaemon() const { return enable_daemon_; }

bool ConfigCenter::IsEnablePrivacyScreen() const {
  return enable_privacy_screen_.load();
}

bool ConfigCenter::IsPortableServicePromptSuppressed() const {
  return portable_service_prompt_suppressed_;
}

std::string ConfigCenter::GetLastPresentedRelease() const {
  return last_presented_release_;
}

int ConfigCenter::SetFileTransferSavePath(const std::string& path) {
  if (path.size() >= 512 || std::any_of(path.begin(), path.end(), [](unsigned char c) { return c < 32 || c == 127; })) return -1;
  std::lock_guard<std::mutex> lock(file_path_mutex_);
  if (StoreValues({{"file_transfer_save_path", path}}) != 0) return -1;
  file_transfer_save_path_ = path;
  return 0;
}

std::string ConfigCenter::GetFileTransferSavePath() const {
  std::lock_guard<std::mutex> lock(file_path_mutex_);
  return file_transfer_save_path_;
}

int ConfigCenter::SetTailscaleEnabled(bool enabled) {
  if (StoreValues({{"tailscale_enabled", enabled ? "true" : "false"}}) != 0)
    return -1;
  tailscale_enabled_.store(enabled);
  return 0;
}

int ConfigCenter::SetTailscaleHostname(const std::string& hostname) {
  std::string value = hostname;
  while (!value.empty() && (value.back() == ' ' || value.back() == '\t' ||
                            value.back() == '\r' || value.back() == '\n'))
    value.pop_back();
  size_t start = 0;
  while (start < value.size() &&
         (value[start] == ' ' || value[start] == '\t' || value[start] == '\r' ||
          value[start] == '\n'))
    ++start;
  value.erase(0, start);
  if (value.size() > 63) return -1;
  if (StoreValues({{"tailscale_hostname", value}}) != 0) return -1;
  std::lock_guard<std::mutex> lock(tailscale_mutex_);
  tailscale_hostname_ = value;
  return 0;
}

int ConfigCenter::SetTailscaleAuthKey(const std::string& auth_key) {
  std::string value = auth_key;
  while (!value.empty() && (value.back() == ' ' || value.back() == '\t' ||
                            value.back() == '\r' || value.back() == '\n'))
    value.pop_back();
  size_t start = 0;
  while (start < value.size() &&
         (value[start] == ' ' || value[start] == '\t' || value[start] == '\r' ||
          value[start] == '\n'))
    ++start;
  value.erase(0, start);
  if (value.size() > 256) return -1;
  try {
    const auto directory =
        std::filesystem::path(config_path_).parent_path() / "tailscale";
    private_file::EnsureDirectory(directory);
    private_file::Write(directory / "authkey", value);
  } catch (const std::exception& error) {
    LOG_WARN("Cannot save Tailscale auth key: {}", error.what());
    return -1;
  }
  std::lock_guard<std::mutex> lock(tailscale_mutex_);
  tailscale_auth_key_ = value;
  return 0;
}

int ConfigCenter::SetTailscaleControlUrl(const std::string& control_url) {
  if (control_url.size() > 512) return -1;
  if (StoreValues({{"tailscale_control_url", control_url}}) != 0) return -1;
  std::lock_guard<std::mutex> lock(tailscale_mutex_);
  tailscale_control_url_ = control_url;
  return 0;
}

std::string ConfigCenter::GetTailscaleHostname() const {
  std::lock_guard<std::mutex> lock(tailscale_mutex_);
  return tailscale_hostname_;
}

std::string ConfigCenter::GetTailscaleAuthKey() const {
  std::lock_guard<std::mutex> lock(tailscale_mutex_);
  return tailscale_auth_key_;
}

std::string ConfigCenter::GetTailscaleControlUrl() const {
  std::lock_guard<std::mutex> lock(tailscale_mutex_);
  return tailscale_control_url_;
}
}  // namespace crossdesk
