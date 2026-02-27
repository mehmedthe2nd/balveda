#define WLR_USE_UNSTABLE

#include "config.hpp"
#include "events.hpp"
#include "state.hpp"
#include "workspace_manager.hpp"

#include <format>
#include <memory>
#include <stdexcept>

#include <hyprland/src/plugins/PluginAPI.hpp>

namespace balveda {

SRuntimeState& state() {
    static SRuntimeState runtime;
    return runtime;
}

} // namespace balveda

APICALL EXPORT std::string PLUGIN_API_VERSION() {
    return HYPRLAND_API_VERSION;
}

APICALL EXPORT PLUGIN_DESCRIPTION_INFO PLUGIN_INIT(HANDLE handle) {
    auto& st = balveda::state();
    st.handle = handle;

    const std::string compositorHash = __hyprland_api_get_hash();
    const std::string clientHash     = __hyprland_api_get_client_hash();

    if (compositorHash != clientHash) {
        HyprlandAPI::addNotification(st.handle, "[balveda] Initialization failed: Hyprland header/runtime hash mismatch.", CHyprColor{1.0, 0.2, 0.2, 1.0}, 6000);
        HyprlandAPI::addNotification(st.handle, std::format("[balveda] compositor hash: {}", compositorHash), CHyprColor{1.0, 0.2, 0.2, 1.0}, 6000);
        HyprlandAPI::addNotification(st.handle, std::format("[balveda] plugin hash: {}", clientHash), CHyprColor{1.0, 0.2, 0.2, 1.0}, 6000);
        throw std::runtime_error("[balveda] version mismatch");
    }

    if (!balveda::registerConfig(st.handle))
        throw std::runtime_error("[balveda] failed to register config keys");

    st.config = balveda::readConfig(st.handle);

    if (!balveda::registerHooks(st.handle))
        throw std::runtime_error("[balveda] failed to register event hooks");

    st.manager       = std::make_shared<balveda::CWorkspaceManager>();
    st.manager->ready = true;
    st.manager->onTopologyChanged();

    return {
        .name        = "balveda",
        .description = "Dynamic workspace manager (compaction + trailing workspace).",
        .author      = "mehmed-ii",
        .version     = "0.2.0",
    };
}

APICALL EXPORT void PLUGIN_EXIT() {
    auto& st = balveda::state();

    st.manager.reset();
    balveda::unregisterHooks();
    st.handle      = nullptr;
}
