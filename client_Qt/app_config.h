#pragma once

#include <QtGlobal>

namespace appcfg {

constexpr const char *kServerHost = "192.168.10.128";
constexpr quint16 kServerPort = 8080;
// Avatar static resource endpoint can be different from binary socket endpoint.
constexpr const char *kAvatarHost = kServerHost;
constexpr quint16 kAvatarPort = 18080;

} // namespace appcfg
