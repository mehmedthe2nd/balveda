#pragma once

#include <cstdint>

#include <hyprland/src/plugins/PluginAPI.hpp>

namespace balveda {

struct SConfig {
    bool    dynamicWorkspaces           = false;
    int64_t dynamicWorkspacesIntervalMs = 80;
    bool    dynamicWorkspacesLog        = false;
};

bool    registerConfig(HANDLE handle);
SConfig readConfig(HANDLE handle);

} // namespace balveda
