#pragma once

#include "config.hpp"

#include <memory>

namespace balveda {

class CWorkspaceManager;

struct SHooks {
    SP<HOOK_CALLBACK_FN> preRender;
    SP<HOOK_CALLBACK_FN> openWindow;
    SP<HOOK_CALLBACK_FN> closeWindow;
    SP<HOOK_CALLBACK_FN> moveWindow;
    SP<HOOK_CALLBACK_FN> moveWorkspace;
    SP<HOOK_CALLBACK_FN> createWorkspace;
    SP<HOOK_CALLBACK_FN> destroyWorkspace;
    SP<HOOK_CALLBACK_FN> monitorAdded;
    SP<HOOK_CALLBACK_FN> monitorRemoved;
    SP<HOOK_CALLBACK_FN> configReloaded;

    void reset() {
        preRender.reset();
        openWindow.reset();
        closeWindow.reset();
        moveWindow.reset();
        moveWorkspace.reset();
        createWorkspace.reset();
        destroyWorkspace.reset();
        monitorAdded.reset();
        monitorRemoved.reset();
        configReloaded.reset();
    }
};

struct SRuntimeState {
    HANDLE                             handle = nullptr;
    SConfig                            config;
    SHooks                             hooks;
    std::shared_ptr<CWorkspaceManager> manager;
};

SRuntimeState& state();

} // namespace balveda
