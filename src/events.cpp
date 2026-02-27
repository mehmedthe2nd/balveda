#include "events.hpp"

#include "config.hpp"
#include "state.hpp"
#include "workspace_manager.hpp"

#include <format>

#include <hyprland/src/debug/log/Logger.hpp>

namespace {

void logIfEnabled(const bool enabled, const std::string& msg) {
    if (!enabled)
        return;

    Log::logger->log(Log::DEBUG, "[balveda] {}", msg);
}

void onTopologyEvent(const char* reason) {
    auto& st = balveda::state();
    if (!st.manager)
        return;

    logIfEnabled(st.config.dynamicWorkspacesLog, std::format("topology event: {}", reason));
    st.manager->onTopologyChanged();
}

bool registerHook(HANDLE handle, const char* eventName, SP<HOOK_CALLBACK_FN>& outHook, HOOK_CALLBACK_FN fn, const bool required) {
    outHook = HyprlandAPI::registerCallbackDynamic(handle, eventName, std::move(fn));
    if (outHook || !required)
        return true;

    return false;
}

} // namespace

bool balveda::registerHooks(HANDLE handle) {
    auto& st = state();

    const auto preRenderCB = [](void*, SCallbackInfo&, std::any) {
        auto& runtime = state();
        if (!runtime.manager)
            return;

        runtime.manager->onPreRender();
    };

    const auto topologyMutationCB = [](void*, SCallbackInfo&, std::any) {
        onTopologyEvent("mutation");
    };

    const auto configReloadCB = [](void*, SCallbackInfo&, std::any) {
        auto& runtime = state();
        if (!runtime.manager)
            return;

        runtime.manager->onConfigReloaded();
    };

    const bool ok = registerHook(handle, "preRender", st.hooks.preRender, preRenderCB, true) &&
        registerHook(handle, "openWindow", st.hooks.openWindow, topologyMutationCB, true) &&
        registerHook(handle, "closeWindow", st.hooks.closeWindow, topologyMutationCB, true) &&
        registerHook(handle, "moveWindow", st.hooks.moveWindow, topologyMutationCB, true) &&
        registerHook(handle, "moveWorkspace", st.hooks.moveWorkspace, topologyMutationCB, false) &&
        registerHook(handle, "createWorkspace", st.hooks.createWorkspace, topologyMutationCB, true) &&
        registerHook(handle, "destroyWorkspace", st.hooks.destroyWorkspace, topologyMutationCB, true) &&
        registerHook(handle, "monitorAdded", st.hooks.monitorAdded, topologyMutationCB, true) &&
        registerHook(handle, "monitorRemoved", st.hooks.monitorRemoved, topologyMutationCB, true) &&
        registerHook(handle, "configReloaded", st.hooks.configReloaded, configReloadCB, true);

    if (!ok)
        st.hooks.reset();

    return ok;
}

void balveda::unregisterHooks() {
    state().hooks.reset();
}
