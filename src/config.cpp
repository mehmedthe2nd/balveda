#include "config.hpp"

#include <algorithm>
#include <any>
#include <cstdint>
#include <string>

namespace {

constexpr const char* CFG_DYNAMIC_WORKSPACES             = "plugin:balveda:dynamic_workspaces";
constexpr const char* CFG_DYNAMIC_WORKSPACES_INTERVAL_MS = "plugin:balveda:dynamic_workspaces_interval_ms";
constexpr const char* CFG_DYNAMIC_WORKSPACES_LOG         = "plugin:balveda:dynamic_workspaces_log";

Hyprlang::INT readInt(HANDLE handle, const char* key, const Hyprlang::INT fallback) {
    const auto* value = HyprlandAPI::getConfigValue(handle, key);

    if (!value)
        return fallback;

    try {
        return std::any_cast<Hyprlang::INT>(value->getValue());
    } catch (...) {
        return fallback;
    }
}

bool addInt(HANDLE handle, const char* key, const Hyprlang::INT v) {
    return HyprlandAPI::addConfigValue(handle, key, Hyprlang::INT{v});
}

} // namespace

bool balveda::registerConfig(HANDLE handle) {
    return addInt(handle, CFG_DYNAMIC_WORKSPACES, 0) && addInt(handle, CFG_DYNAMIC_WORKSPACES_INTERVAL_MS, 80) && addInt(handle, CFG_DYNAMIC_WORKSPACES_LOG, 0);
}

balveda::SConfig balveda::readConfig(HANDLE handle) {
    SConfig cfg;
    cfg.dynamicWorkspaces           = readInt(handle, CFG_DYNAMIC_WORKSPACES, 0) != 0;
    cfg.dynamicWorkspacesIntervalMs = std::max<int64_t>(16, readInt(handle, CFG_DYNAMIC_WORKSPACES_INTERVAL_MS, 80));
    cfg.dynamicWorkspacesLog        = readInt(handle, CFG_DYNAMIC_WORKSPACES_LOG, 0) != 0;
    return cfg;
}
