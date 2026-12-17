// Verifies that Tailscale settings persist and that the auth key is kept out
// of config.ini in the user-only tailscale/authkey file.

#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

#ifndef _WIN32
#include <sys/stat.h>
#endif

#include "config_center/config_center.h"

namespace {

std::string ReadAll(const std::filesystem::path& path) {
  std::ifstream input(path, std::ios::binary);
  std::ostringstream buffer;
  buffer << input.rdbuf();
  return buffer.str();
}

}  // namespace

int main() {
  const auto directory =
      std::filesystem::temp_directory_path() / "crossdesk-config-tailscale-test";
  std::error_code error;
  std::filesystem::remove_all(directory, error);
  std::filesystem::create_directories(directory);
  const auto config_path = directory / "config.ini";

  {
    crossdesk::ConfigCenter config(config_path.string());
    assert(config.SetTailscaleEnabled(true) == 0);
    assert(config.SetTailscaleHostname("instabox") == 0);
    assert(config.SetTailscaleAuthKey("tskey-test-secret") == 0);
    assert(config.IsTailscaleEnabled());
    assert(config.GetTailscaleHostname() == "instabox");
    assert(config.GetTailscaleAuthKey() == "tskey-test-secret");
  }

  const auto ini = ReadAll(config_path);
  assert(ini.find("tailscale_enabled") != std::string::npos);
  assert(ini.find("tailscale_hostname") != std::string::npos);
  assert(ini.find("tskey-test-secret") == std::string::npos);
  const auto key_path = directory / "tailscale" / "authkey";
  assert(ReadAll(key_path) == "tskey-test-secret");
#ifndef _WIN32
  struct stat info {};
  assert(stat(key_path.c_str(), &info) == 0);
  assert((info.st_mode & 0777) == 0600);
#endif

  {
    crossdesk::ConfigCenter config(config_path.string());
    assert(config.IsTailscaleEnabled());
    assert(config.GetTailscaleHostname() == "instabox");
    assert(config.GetTailscaleAuthKey() == "tskey-test-secret");
  }

  std::filesystem::remove_all(directory, error);
  std::cout << "config_center_tailscale_test passed\n";
  return 0;
}
