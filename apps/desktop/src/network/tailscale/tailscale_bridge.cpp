/*
 * Copyright (c) 2026 by DI JUNKUN, All Rights Reserved.
 */

#include "network/tailscale/tailscale_bridge.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <thread>
#include <utility>

#include <httplib.h>
#include <nlohmann/json.hpp>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <ws2tcpip.h>
#else
extern char** environ;
#include <arpa/inet.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif
#endif

namespace crossdesk {
namespace {

using Json = nlohmann::json;
namespace fs = std::filesystem;

std::string Lower(std::string value) {
  std::transform(value.begin(), value.end(), value.begin(),
                 [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return value;
}

std::string TrimTrailingDot(std::string value) {
  while (!value.empty() && value.back() == '.') value.pop_back();
  return value;
}

std::string SanitizeHostname(std::string value) {
  std::string out;
  for (unsigned char c : value) {
    if (std::isalnum(c)) {
      out.push_back(static_cast<char>(std::tolower(c)));
    } else if (!out.empty() && out.back() != '-') {
      out.push_back('-');
    }
    if (out.size() >= 63) break;
  }
  while (!out.empty() && out.back() == '-') out.pop_back();
  while (!out.empty() && out.front() == '-') out.erase(out.begin());
  return out;
}

fs::path ExecutablePath() {
#ifdef _WIN32
  std::wstring buffer(32768, L'\0');
  const DWORD size =
      GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
  if (!size) return {};
  buffer.resize(size);
  return fs::path(buffer);
#elif defined(__APPLE__)
  uint32_t size = 0;
  _NSGetExecutablePath(nullptr, &size);
  std::string buffer(size, '\0');
  if (_NSGetExecutablePath(buffer.data(), &size) != 0) return {};
  std::error_code error;
  auto path = fs::weakly_canonical(fs::path(buffer.c_str()), error);
  return error ? fs::path(buffer.c_str()) : path;
#else
  std::array<char, 4096> buffer{};
  const auto count = readlink("/proc/self/exe", buffer.data(), buffer.size() - 1);
  if (count <= 0) return {};
  return fs::path(std::string(buffer.data(), static_cast<size_t>(count)));
#endif
}

fs::path FindHelper() {
  if (const char* configured = std::getenv("CROSSDESK_TAILSCALED")) {
    if (*configured) return fs::path(configured);
  }
#ifdef _WIN32
  constexpr const char* kName = "crossdesk-tailscaled.exe";
#else
  constexpr const char* kName = "crossdesk-tailscaled";
#endif
  const auto executable = ExecutablePath();
  if (executable.empty()) return fs::path(kName);
  const auto dir = executable.parent_path();
  if (fs::exists(dir / kName)) return dir / kName;
#ifdef __APPLE__
  const auto resources = dir.parent_path() / "Resources" / kName;
  if (fs::exists(resources)) return resources;
#endif
  return dir / kName;
}

}  // namespace

bool IsTailscaleAddressLiteral(const std::string& host) {
  const auto trimmed = TrimTrailingDot(host);
  // Parse dotted-quad IPv4 manually so this check does not depend on the
  // platform's sockets library being initialized (notably on Windows).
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
  const auto lower = Lower(trimmed);
  return lower.rfind("fd7a:115c:a1e0:", 0) == 0;
}

struct TailscaleBridge::Impl {
  long pid = -1;
  int api_port = 0;
#ifndef _WIN32
  int stdin_fd = -1;
  int stdout_fd = -1;
#else
  HANDLE process = nullptr;
  HANDLE stdin_write = nullptr;
#endif
  std::chrono::steady_clock::time_point last_poll{};
  fs::path state_dir;
  fs::path log_path;

  bool Request(const std::string& method, const std::string& path,
               const std::string& body, Json& out, std::string& error) {
    if (!api_port) {
      error = "Tailscale helper is not running";
      return false;
    }
    httplib::Client cli("http://127.0.0.1:" + std::to_string(api_port));
    cli.set_connection_timeout(0, 500000);
    cli.set_read_timeout(2, 0);
    cli.set_write_timeout(1, 0);
    httplib::Result result;
    if (method == "GET") {
      result = cli.Get(path);
    } else if (method == "DELETE") {
      result = cli.Delete(path);
    } else {
      result = cli.Post(path, body, "application/json");
    }
    if (!result) {
      error = "Tailscale helper request failed: " +
              httplib::to_string(result.error());
      return false;
    }
    try {
      out = Json::parse(result->body.empty() ? "{}" : result->body);
    } catch (...) {
      error = "Tailscale helper returned invalid JSON";
      return false;
    }
    if (result->status < 200 || result->status >= 300) {
      error = out.value("error", "Tailscale helper error " +
                                     std::to_string(result->status));
      return false;
    }
    return true;
  }

  std::string TailLog() const {
    std::ifstream input(log_path, std::ios::binary);
    if (!input) return {};
    std::ostringstream buffer;
    buffer << input.rdbuf();
    auto text = buffer.str();
    if (text.size() > 2000) text = text.substr(text.size() - 2000);
    return text;
  }

  bool ProcessAlive() {
#ifdef _WIN32
    return process != nullptr;
#else
    if (pid <= 0) return false;
    int status = 0;
    const pid_t result = waitpid(static_cast<pid_t>(pid), &status, WNOHANG);
    if (result == 0) return true;
    pid = -1;
    api_port = 0;
    if (stdin_fd >= 0) {
      close(stdin_fd);
      stdin_fd = -1;
    }
    return false;
#endif
  }

  bool Start(const TailscaleConfig& config, const fs::path& directory,
             const fs::path& log, TailscaleStatus& status) {
    state_dir = directory;
    log_path = log;
    std::error_code ec;
    fs::create_directories(state_dir, ec);
    if (log_path.has_parent_path()) fs::create_directories(log_path.parent_path(), ec);
    const auto helper = FindHelper();
    if (!fs::exists(helper)) {
      status.state = "error";
      status.error = "Tailscale helper not found: " + helper.string();
      return false;
    }
    const auto& hostname = config.hostname;

#ifndef _WIN32
    int out_pipe[2] = {-1, -1};
    int in_pipe[2] = {-1, -1};
    if (pipe(out_pipe) != 0 || pipe(in_pipe) != 0) {
      status.state = "error";
      status.error = "Cannot create Tailscale helper pipes";
      return false;
    }
    fcntl(out_pipe[0], F_SETFD, FD_CLOEXEC);
    fcntl(out_pipe[1], F_SETFD, FD_CLOEXEC);
    fcntl(in_pipe[0], F_SETFD, FD_CLOEXEC);
    fcntl(in_pipe[1], F_SETFD, FD_CLOEXEC);

    std::vector<std::string> args{helper.string(), "--state-dir", state_dir.string(),
                                  "--hostname", hostname, "--api-listen",
                                  "127.0.0.1:0"};
    std::vector<char*> argv;
    for (auto& arg : args) argv.push_back(arg.data());
    argv.push_back(nullptr);

    std::vector<std::string> environment;
    for (char** item = environ; item && *item; ++item) {
      const std::string_view entry(*item);
      if (entry.rfind("CROSSDESK_TAILSCALE_AUTHKEY=", 0) == 0 ||
          entry.rfind("CROSSDESK_TAILSCALE_CONTROL_URL=", 0) == 0)
        continue;
      environment.emplace_back(*item);
    }
    environment.emplace_back("CROSSDESK_TAILSCALE_AUTHKEY=" + config.auth_key);
    environment.emplace_back("CROSSDESK_TAILSCALE_CONTROL_URL=" + config.control_url);
    std::vector<char*> envp;
    for (auto& entry : environment) envp.push_back(entry.data());
    envp.push_back(nullptr);

    const pid_t child = fork();
    if (child < 0) {
      close(out_pipe[0]);
      close(out_pipe[1]);
      close(in_pipe[0]);
      close(in_pipe[1]);
      status.state = "error";
      status.error = "Cannot start Tailscale helper";
      return false;
    }
    if (child == 0) {
      dup2(in_pipe[0], STDIN_FILENO);
      dup2(out_pipe[1], STDOUT_FILENO);
      const int log_fd =
          open(log_path.c_str(), O_CREAT | O_WRONLY | O_APPEND, 0600);
      if (log_fd >= 0) {
        dup2(log_fd, STDERR_FILENO);
        if (log_fd > STDERR_FILENO) close(log_fd);
      }
      if (out_pipe[0] > STDERR_FILENO) close(out_pipe[0]);
      if (out_pipe[1] > STDERR_FILENO) close(out_pipe[1]);
      if (in_pipe[0] > STDERR_FILENO) close(in_pipe[0]);
      if (in_pipe[1] > STDERR_FILENO) close(in_pipe[1]);
      execve(helper.c_str(), argv.data(), envp.data());
      _exit(127);
    }
    close(out_pipe[1]);
    close(in_pipe[0]);
    pid = child;
    stdin_fd = in_pipe[1];
    stdout_fd = out_pipe[0];

    std::string line;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(6);
    while (line.find('\n') == std::string::npos) {
      const auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(
                                 deadline - std::chrono::steady_clock::now())
                                 .count();
      if (remaining <= 0) break;
      pollfd descriptor{stdout_fd, POLLIN, 0};
      const int ready = poll(&descriptor, 1, static_cast<int>(remaining));
      if (ready <= 0) break;
      char buffer[512];
      const ssize_t count = read(stdout_fd, buffer, sizeof(buffer));
      if (count <= 0) break;
      line.append(buffer, static_cast<size_t>(count));
      if (line.size() > 4096) break;
    }
    if (line.empty() || line.find('\n') == std::string::npos) {
      Stop();
      status.state = "error";
      status.error = "Tailscale helper failed to start";
      const auto tail = TailLog();
      if (!tail.empty()) status.error += ": " + tail.substr(tail.rfind('\n') + 1);
      return false;
    }
    try {
      const auto hello = Json::parse(line.substr(0, line.find('\n')));
      api_port = std::stoi(hello.at("api").get<std::string>().substr(
          hello.at("api").get<std::string>().rfind(':') + 1));
    } catch (...) {
      Stop();
      status.state = "error";
      status.error = "Tailscale helper returned an invalid handshake";
      return false;
    }
    close(stdout_fd);
    stdout_fd = -1;
    return true;
#else
    SECURITY_ATTRIBUTES attributes{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
    HANDLE out_read = nullptr, out_write = nullptr;
    HANDLE in_read = nullptr, in_write = nullptr;
    if (!CreatePipe(&out_read, &out_write, &attributes, 0) ||
        !CreatePipe(&in_read, &in_write, &attributes, 0)) {
      status.state = "error";
      status.error = "Cannot create Tailscale helper pipes";
      return false;
    }
    SetHandleInformation(out_read, HANDLE_FLAG_INHERIT, 0);
    SetHandleInformation(in_write, HANDLE_FLAG_INHERIT, 0);
    HANDLE log_handle = CreateFileW(log_path.wstring().c_str(), FILE_APPEND_DATA,
                                    FILE_SHARE_READ | FILE_SHARE_WRITE, &attributes,
                                    OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (log_handle == INVALID_HANDLE_VALUE) log_handle = nullptr;

    auto quote = [](const std::string& value) {
      std::string out = "\"";
      for (char c : value) {
        if (c == '"') out += "\\\"";
        else out += c;
      }
      out += "\"";
      return out;
    };
    std::string command = quote(helper.string()) + " --state-dir " +
                          quote(state_dir.string()) + " --hostname " +
                          quote(hostname) + " --api-listen 127.0.0.1:0";
    if (!config.auth_key.empty())
      command += " --auth-key " + quote(config.auth_key);
    if (!config.control_url.empty())
      command += " --control-url " + quote(config.control_url);
    std::vector<wchar_t> command_line(command.begin(), command.end());
    command_line.push_back(L'\0');

    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdInput = in_read;
    startup.hStdOutput = out_write;
    startup.hStdError = log_handle ? log_handle : GetStdHandle(STD_ERROR_HANDLE);
    PROCESS_INFORMATION info{};
    const BOOL created = CreateProcessW(
        helper.wstring().c_str(), command_line.data(), nullptr, nullptr, TRUE,
        CREATE_NO_WINDOW, nullptr, nullptr, &startup, &info);
    if (log_handle) CloseHandle(log_handle);
    CloseHandle(out_write);
    CloseHandle(in_read);
    if (!created) {
      CloseHandle(out_read);
      CloseHandle(in_write);
      status.state = "error";
      status.error = "Cannot start Tailscale helper";
      return false;
    }
    process = info.hProcess;
    CloseHandle(info.hThread);
    pid = static_cast<long>(info.dwProcessId);
    stdin_write = in_write;
    std::string line;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(6);
    while (line.find('\n') == std::string::npos &&
           std::chrono::steady_clock::now() < deadline) {
      DWORD available = 0;
      if (PeekNamedPipe(out_read, nullptr, 0, nullptr, &available, nullptr) && available) {
        char buffer[512];
        DWORD count = 0;
        if (ReadFile(out_read, buffer, std::min<DWORD>(available, sizeof(buffer)), &count, nullptr) && count)
          line.append(buffer, count);
      } else {
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
      }
    }
    CloseHandle(out_read);
    if (line.empty() || line.find('\n') == std::string::npos) {
      Stop();
      status.state = "error";
      status.error = "Tailscale helper failed to start";
      return false;
    }
    try {
      const auto hello = Json::parse(line.substr(0, line.find('\n')));
      const auto api = hello.at("api").get<std::string>();
      api_port = std::stoi(api.substr(api.rfind(':') + 1));
    } catch (...) {
      Stop();
      status.state = "error";
      status.error = "Tailscale helper returned an invalid handshake";
      return false;
    }
    return true;
#endif
  }

  void Stop() {
#ifdef _WIN32
    if (stdin_write) {
      CloseHandle(stdin_write);
      stdin_write = nullptr;
    }
    if (process) {
      if (WaitForSingleObject(process, 2000) != WAIT_OBJECT_0) {
        TerminateProcess(process, 0);
        WaitForSingleObject(process, 1000);
      }
      CloseHandle(process);
      process = nullptr;
    }
    pid = -1;
    api_port = 0;
#else
    if (stdin_fd >= 0) {
      close(stdin_fd);
      stdin_fd = -1;
    }
    if (pid > 0) {
      bool exited = false;
      for (int i = 0; i < 100; ++i) {
        int status = 0;
        const pid_t result = waitpid(static_cast<pid_t>(pid), &status, WNOHANG);
        if (result != 0) {
          exited = true;
          break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
      }
      if (!exited) {
        kill(static_cast<pid_t>(pid), SIGTERM);
        for (int i = 0; i < 50; ++i) {
          int status = 0;
          if (waitpid(static_cast<pid_t>(pid), &status, WNOHANG) != 0) {
            exited = true;
            break;
          }
          std::this_thread::sleep_for(std::chrono::milliseconds(20));
        }
        if (!exited) {
          kill(static_cast<pid_t>(pid), SIGKILL);
          int status = 0;
          waitpid(static_cast<pid_t>(pid), &status, 0);
        }
      }
    }
    if (stdout_fd >= 0) {
      close(stdout_fd);
      stdout_fd = -1;
    }
    pid = -1;
    api_port = 0;
#endif
  }
};

TailscaleBridge::TailscaleBridge() : impl_(std::make_unique<Impl>()) {}
TailscaleBridge::~TailscaleBridge() { Stop(); }

std::string TailscaleBridge::DefaultHostname() const {
  std::array<char, 256> buffer{};
#ifdef _WIN32
  DWORD size = static_cast<DWORD>(buffer.size());
  if (!GetComputerNameA(buffer.data(), &size)) return "crossdesk";
  std::string raw(buffer.data(), size);
#else
  if (gethostname(buffer.data(), buffer.size() - 1) != 0) return "crossdesk";
  std::string raw(buffer.data());
#endif
  const auto cleaned = SanitizeHostname(raw);
  return cleaned.empty() ? "crossdesk" : cleaned;
}

void TailscaleBridge::Stop() {
  if (impl_) impl_->Stop();
  if (status_.state != "disabled") {
    status_ = {};
    status_.state = "disabled";
  }
}

void TailscaleBridge::Configure(const TailscaleConfig& config,
                                const std::filesystem::path& state_dir,
                                const std::filesystem::path& log_path) {
  TailscaleConfig effective = config;
  if (effective.enabled && effective.hostname.empty())
    effective.hostname = DefaultHostname();
  const bool unchanged = effective == config_ && state_dir == impl_->state_dir &&
                         log_path == impl_->log_path &&
                         (!effective.enabled || impl_->ProcessAlive()) &&
                         status_.state != "error";
  if (unchanged) return;
  impl_->Stop();
  config_ = effective;
  status_ = {};
  status_.hostname = config_.hostname;
  if (!config_.enabled) {
    status_.state = "disabled";
    return;
  }
  status_.state = "starting";
  std::string error;
  if (!impl_->Start(config_, state_dir, log_path, status_)) {
    if (status_.state != "error") status_.state = "error";
    if (status_.error.empty()) status_.error = error;
    return;
  }
  impl_->last_poll = {};
  Poll();
}

void TailscaleBridge::Poll() {
  if (!config_.enabled) return;
  if (!impl_->ProcessAlive()) {
    if (status_.state != "error" && status_.state != "disabled") {
      status_.state = "error";
      status_.error = "Tailscale helper exited";
    }
    return;
  }
  const auto now = std::chrono::steady_clock::now();
  if (impl_->last_poll.time_since_epoch().count() != 0 &&
      now - impl_->last_poll < std::chrono::seconds(1))
    return;
  impl_->last_poll = now;
  Json out;
  std::string error;
  if (!impl_->Request("GET", "/status", "", out, error)) {
    if (status_.state == "running") {
      status_.state = "error";
      status_.error = error;
    }
    return;
  }
  try {
    status_.state = out.value("state", "error");
    status_.error = out.value("error", "");
    status_.ip = out.value("ip", "");
    status_.ipv6 = out.value("ipv6", "");
    status_.hostname = out.value("hostname", config_.hostname);
    status_.dns_name = out.value("dns_name", "");
    status_.auth_url = out.value("auth_url", "");
    status_.tcp_listen_port = out.value("tcp_listen_port", 0);
    status_.udp_sessions = out.value("udp_sessions", 0);
    status_.peers.clear();
    if (out.contains("peers") && out["peers"].is_array()) {
      for (const auto& entry : out["peers"]) {
        TailscalePeerInfo peer;
        peer.ip = entry.value("ip", "");
        peer.hostname = entry.value("hostname", "");
        peer.dns_name = entry.value("dns_name", "");
        peer.online = entry.value("online", false);
        if (!peer.ip.empty()) status_.peers.push_back(std::move(peer));
      }
    }
  } catch (...) {
    status_.state = "error";
    status_.error = "Invalid Tailscale status";
  }
}

bool TailscaleBridge::active() const { return status_.running(); }

std::string TailscaleBridge::local_ip() const { return status_.ip; }

bool TailscaleBridge::IsTailnetHost(const std::string& host) const {
  if (IsTailscaleAddressLiteral(host)) return true;
  const auto lower = Lower(TrimTrailingDot(host));
  if (lower.empty()) return false;
  for (const auto& peer : status_.peers) {
    if (Lower(peer.hostname) == lower) return true;
    const auto dns = Lower(TrimTrailingDot(peer.dns_name));
    if (!dns.empty() && dns == lower) return true;
    const auto dot = dns.find('.');
    if (dot != std::string::npos && dns.substr(0, dot) == lower) return true;
  }
  return false;
}

bool TailscaleBridge::OpenTcpForward(const std::string& host, unsigned port,
                                     TcpForward& out, std::string& error) {
  Json body = {{"host", host}, {"port", port}};
  Json reply;
  if (!impl_->Request("POST", "/tcp/dial", body.dump(), reply, error))
    return false;
  try {
    out.port = reply.at("port").get<unsigned>();
    out.peer = reply.value("peer", "");
    out.local = reply.value("local", status_.ip);
  } catch (...) {
    error = "Invalid Tailscale dial reply";
    return false;
  }
  if (!out.port || out.peer.empty()) {
    error = "Invalid Tailscale dial reply";
    return false;
  }
  return true;
}

std::string TailscaleBridge::LookupIncomingPeer(unsigned source_port) {
  for (int attempt = 0; attempt < 8; ++attempt) {
    Json reply;
    std::string error;
    if (impl_->Request("GET", "/tcp/peer?port=" + std::to_string(source_port), "",
                       reply, error)) {
      const auto peer = reply.value("peer", "");
      if (!peer.empty()) return peer;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(25));
  }
  return {};
}

bool TailscaleBridge::StartTcpListener(unsigned tailnet_port, unsigned local_port,
                                       std::string& error) {
  Json body = {{"port", tailnet_port}, {"local_port", local_port}};
  Json reply;
  return impl_->Request("POST", "/tcp/listen", body.dump(), reply, error);
}

void TailscaleBridge::StopTcpListener() {
  Json reply;
  std::string error;
  impl_->Request("POST", "/tcp/unlisten", "{}", reply, error);
}

bool TailscaleBridge::AddUdpSession(unsigned local_port, unsigned remote_port,
                                    const std::string& peer, std::string& error) {
  Json body = {{"local_port", local_port},
               {"remote_port", remote_port},
               {"peer", peer}};
  Json reply;
  return impl_->Request("POST", "/udp/session", body.dump(), reply, error);
}

void TailscaleBridge::RemoveUdpSession(unsigned local_port) {
  if (!local_port) return;
  Json reply;
  std::string error;
  impl_->Request("DELETE", "/udp/session?local_port=" + std::to_string(local_port),
                 "", reply, error);
}

}  // namespace crossdesk
