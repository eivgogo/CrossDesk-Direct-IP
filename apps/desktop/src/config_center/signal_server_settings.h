/*
 * @Author: DI JUNKUN
 * @Date: 2026-10-09
 * Copyright (c) 2026 by DI JUNKUN, All Rights Reserved.
 */

#ifndef _SIGNAL_SERVER_SETTINGS_H_
#define _SIGNAL_SERVER_SETTINGS_H_

#include <tuple>

#include "config_center.h"

namespace crossdesk {

// Include the identity namespace as well as the effective endpoint. There is
// no built-in public server: an empty tuple host/port means ID connections are
// unavailable until the user configures and enables their own server.
inline auto GetSignalServerSettings(const ConfigCenter& config) {
  const bool configured = config.HasIdServer();
  return std::make_tuple(
      configured,
      configured ? config.GetSignalServerHost() : std::string{},
      configured ? config.GetSignalServerPort() : 0);
}

// The proxy changes the signaling route, but does not change the ID namespace.
inline auto GetSignalingRoute(const ConfigCenter& config) {
  return std::make_pair(GetSignalServerSettings(config), config.GetSignalingProxy());
}

}  // namespace crossdesk

#endif