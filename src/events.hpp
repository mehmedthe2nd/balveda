#pragma once

#include <hyprland/src/plugins/PluginAPI.hpp>

namespace balveda {

bool registerHooks(HANDLE handle);
void unregisterHooks();

} // namespace balveda
