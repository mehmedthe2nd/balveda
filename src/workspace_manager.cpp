#include "workspace_manager.hpp"

#include "config.hpp"
#include "state.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <format>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include <hyprland/src/Compositor.hpp>
#include <hyprland/src/debug/log/Logger.hpp>
#include <hyprland/src/desktop/Workspace.hpp>
#include <hyprland/src/desktop/state/FocusState.hpp>
#include <hyprland/src/desktop/view/Window.hpp>
#include <hyprland/src/helpers/Monitor.hpp>

namespace {

template <typename T>
void hashCombine(size_t& seed, const T& value) {
    seed ^= std::hash<T>{}(value) + 0x9e3779b97f4a7c15ULL + (seed << 6U) + (seed >> 2U);
}

void debugLog(const bool enabled, const std::string& message) {
    if (!enabled)
        return;

    Log::logger->log(Log::DEBUG, "[balveda] {}", message);
}

MONITORID monitorIDForWindow(const PHLWINDOW& w) {
    if (!w)
        return MONITOR_INVALID;

    if (w->m_workspace)
        return w->m_workspace->monitorID();

    return w->monitorID();
}

bool isManagedMappedWindow(const PHLWINDOW& w) {
    if (!Desktop::View::validMapped(w))
        return false;

    if (!w->m_workspace || w->m_workspace->m_isSpecialWorkspace)
        return false;

    return w->workspaceID() > 0 && !w->onSpecialWorkspace();
}

} // namespace

bool balveda::CWorkspaceManager::isEnabled() const {
    const auto& st = state();
    return st.config.dynamicWorkspaces;
}

bool balveda::CWorkspaceManager::shouldManageWorkspaceID(const int64_t id) const {
    return id > 0;
}

bool balveda::CWorkspaceManager::shouldManageWorkspace(const PHLWORKSPACE& ws) const {
    if (!valid(ws))
        return false;

    if (ws->m_isSpecialWorkspace)
        return false;

    return shouldManageWorkspaceID(ws->m_id);
}

MONITORID balveda::CWorkspaceManager::activeMonitorID() const {
    const auto focus = Desktop::focusState();
    if (!focus)
        return MONITOR_INVALID;

    const auto monitor = focus->monitor();
    if (!monitor || monitor->m_id == MONITOR_INVALID)
        return MONITOR_INVALID;

    return monitor->m_id;
}

MONITORID balveda::CWorkspaceManager::fallbackMonitorID() const {
    if (!g_pCompositor)
        return MONITOR_INVALID;

    for (const auto& monitor : g_pCompositor->m_monitors) {
        if (!monitor || monitor->m_id == MONITOR_INVALID)
            continue;

        return monitor->m_id;
    }

    return MONITOR_INVALID;
}

size_t balveda::CWorkspaceManager::computeTopologyHash() const {
    if (!g_pCompositor)
        return 0;

    size_t seed = 0;

    std::vector<std::pair<MONITORID, WORKSPACEID>> monitorData;
    monitorData.reserve(g_pCompositor->m_monitors.size());
    for (const auto& monitor : g_pCompositor->m_monitors) {
        if (!monitor || monitor->m_id == MONITOR_INVALID)
            continue;

        monitorData.emplace_back(monitor->m_id, monitor->activeWorkspaceID());
    }
    std::ranges::sort(monitorData);

    for (const auto& [monID, activeWsID] : monitorData) {
        hashCombine(seed, monID);
        hashCombine(seed, activeWsID);
    }

    std::vector<std::pair<WORKSPACEID, MONITORID>> workspaceData;
    for (const auto& ws : g_pCompositor->getWorkspacesCopy()) {
        if (!shouldManageWorkspace(ws))
            continue;

        workspaceData.emplace_back(ws->m_id, ws->monitorID());
    }
    std::ranges::sort(workspaceData);

    for (const auto& [wsID, monID] : workspaceData) {
        hashCombine(seed, wsID);
        hashCombine(seed, monID);
    }

    std::vector<std::tuple<uintptr_t, WORKSPACEID, MONITORID>> windowData;
    windowData.reserve(g_pCompositor->m_windows.size());
    for (const auto& window : g_pCompositor->m_windows) {
        if (!isManagedMappedWindow(window))
            continue;

        windowData.emplace_back(reinterpret_cast<uintptr_t>(window.get()), window->workspaceID(), monitorIDForWindow(window));
    }
    std::ranges::sort(windowData);

    for (const auto& [windowPtr, wsID, monID] : windowData) {
        hashCombine(seed, windowPtr);
        hashCombine(seed, wsID);
        hashCombine(seed, monID);
    }

    return seed;
}

void balveda::CWorkspaceManager::damageAllMonitors() const {
    if (!g_pCompositor)
        return;

    for (const auto& monitor : g_pCompositor->m_monitors) {
        if (!monitor || monitor->m_id == MONITOR_INVALID)
            continue;

        monitor->addDamage(monitor->logicalBox());
        g_pCompositor->scheduleFrameForMonitor(monitor);
    }
}

void balveda::CWorkspaceManager::onTopologyChanged() {
    dirty = true;
}

void balveda::CWorkspaceManager::onConfigReloaded() {
    auto& st  = state();
    st.config = readConfig(st.handle);

    dirty        = true;
    topologyHash = 0;
    debugLog(st.config.dynamicWorkspacesLog, "config reloaded");
}

void balveda::CWorkspaceManager::onPreRender() {
    auto& st = state();

    if (!ready || !isEnabled())
        return;

    if (!g_pCompositor || g_pCompositor->m_unsafeState)
        return;

    const auto now      = std::chrono::steady_clock::now();
    const auto interval = std::chrono::milliseconds(st.config.dynamicWorkspacesIntervalMs);
    if (lastRunAt.time_since_epoch().count() != 0 && now - lastRunAt < interval)
        return;

    const auto currentTopologyHash = computeTopologyHash();
    if (!dirty && currentTopologyHash == topologyHash)
        return;

    lastRunAt    = now;
    topologyHash = currentTopologyHash;
    (void)reconcile();
}

bool balveda::CWorkspaceManager::ensureWorkspaceExists(const int64_t id, const MONITORID preferredMonitorID, const bool createdEmpty, PHLWORKSPACE& outWorkspace,
                                                       bool* outCreated) {
    outWorkspace = nullptr;
    if (outCreated)
        *outCreated = false;

    if (!g_pCompositor || !shouldManageWorkspaceID(id))
        return false;

    const auto existing = g_pCompositor->getWorkspaceByID(id);
    if (shouldManageWorkspace(existing)) {
        outWorkspace = existing;
        return true;
    }

    MONITORID chosenMonitorID = MONITOR_INVALID;
    if (preferredMonitorID != MONITOR_INVALID && g_pCompositor->getMonitorFromID(preferredMonitorID))
        chosenMonitorID = preferredMonitorID;

    if (chosenMonitorID == MONITOR_INVALID)
        chosenMonitorID = activeMonitorID();

    if (chosenMonitorID == MONITOR_INVALID)
        chosenMonitorID = fallbackMonitorID();

    if (chosenMonitorID == MONITOR_INVALID)
        return false;

    outWorkspace = g_pCompositor->createNewWorkspace(id, chosenMonitorID, std::to_string(id), createdEmpty);
    if (!shouldManageWorkspace(outWorkspace))
        return false;

    if (outCreated)
        *outCreated = true;

    return true;
}

int balveda::CWorkspaceManager::moveAllWindows(const PHLWORKSPACE& src, const PHLWORKSPACE& dst) const {
    if (!shouldManageWorkspace(src) || !shouldManageWorkspace(dst) || src == dst)
        return 0;

    std::vector<PHLWINDOW> toMove;
    toMove.reserve(g_pCompositor->m_windows.size());

    for (const auto& window : g_pCompositor->m_windows) {
        if (!isManagedMappedWindow(window))
            continue;

        if (window->workspaceID() != src->m_id)
            continue;

        toMove.push_back(window);
    }

    for (const auto& window : toMove)
        g_pCompositor->moveWindowToWorkspaceSafe(window, dst);

    return static_cast<int>(toMove.size());
}

bool balveda::CWorkspaceManager::maybeFollowMovedActiveWorkspace(const std::vector<std::pair<int64_t, int64_t>>& mapping) const {
    if (mapping.empty() || !g_pCompositor)
        return false;

    std::unordered_map<int64_t, int64_t> map;
    map.reserve(mapping.size());
    for (const auto& [src, dst] : mapping)
        map[src] = dst;

    bool changed = false;
    for (const auto& monitor : g_pCompositor->m_monitors) {
        if (!monitor || monitor->m_id == MONITOR_INVALID)
            continue;

        const auto activeID = monitor->activeWorkspaceID();
        const auto it       = map.find(activeID);
        if (it == map.end())
            continue;

        const auto targetID = it->second;
        if (targetID == activeID)
            continue;

        const auto targetWorkspace = g_pCompositor->getWorkspaceByID(targetID);
        if (!shouldManageWorkspace(targetWorkspace))
            continue;

        monitor->changeWorkspace(targetWorkspace, false, true, false);
        changed = true;
    }

    return changed;
}

bool balveda::CWorkspaceManager::reconcile() {
    if (!isEnabled() || !g_pCompositor || g_pCompositor->m_unsafeState)
        return false;

    if (reconciling)
        return false;

    reconciling = true;
    dirty       = false;
    struct SReconcileGuard {
        bool& flag;
        ~SReconcileGuard() {
            flag = false;
        }
    } guard{.flag = reconciling};

    auto&      st      = state();
    const bool verbose = st.config.dynamicWorkspacesLog;

    std::vector<int64_t>        occupiedIDs;
    std::unordered_set<int64_t> seen;
    occupiedIDs.reserve(g_pCompositor->m_windows.size());
    seen.reserve(g_pCompositor->m_windows.size());

    for (const auto& window : g_pCompositor->m_windows) {
        if (!isManagedMappedWindow(window))
            continue;

        const auto wsID = window->workspaceID();
        if (!seen.emplace(wsID).second)
            continue;

        occupiedIDs.push_back(wsID);
    }

    std::ranges::sort(occupiedIDs);

    std::vector<std::pair<int64_t, int64_t>> mapping;
    mapping.reserve(occupiedIDs.size());

    for (size_t i = 0; i < occupiedIDs.size(); ++i) {
        const auto srcID = occupiedIDs[i];
        const auto dstID = static_cast<int64_t>(i + 1);
        if (srcID == dstID)
            continue;

        const auto srcWorkspace = g_pCompositor->getWorkspaceByID(srcID);
        if (!shouldManageWorkspace(srcWorkspace))
            continue;

        mapping.emplace_back(srcID, dstID);
    }

    MONITORID preferredMonitorID = activeMonitorID();
    if (preferredMonitorID == MONITOR_INVALID)
        preferredMonitorID = fallbackMonitorID();

    bool changed = false;

    // Pass A: ensure all destinations exist before any move.
    std::unordered_map<int64_t, PHLWORKSPACE> dstWorkspaces;
    dstWorkspaces.reserve(mapping.size());

    for (const auto& [srcID, dstID] : mapping) {
        (void)srcID;
        if (dstWorkspaces.contains(dstID))
            continue;

        PHLWORKSPACE dstWorkspace = nullptr;
        bool         created      = false;
        if (!ensureWorkspaceExists(dstID, preferredMonitorID, true, dstWorkspace, &created)) {
            dirty        = true;
            topologyHash = 0;
            debugLog(verbose, std::format("failed preparing destination workspace {}", dstID));
            return changed;
        }

        dstWorkspaces.emplace(dstID, dstWorkspace);
        changed = changed || created;
    }

    // Pass B: execute moves in ascending source order.
    for (const auto& [srcID, dstID] : mapping) {
        const auto srcWorkspace = g_pCompositor->getWorkspaceByID(srcID);
        if (!shouldManageWorkspace(srcWorkspace))
            continue;

        const auto dstIt = dstWorkspaces.find(dstID);
        if (dstIt == dstWorkspaces.end() || !shouldManageWorkspace(dstIt->second))
            continue;

        const int moved = moveAllWindows(srcWorkspace, dstIt->second);
        if (moved <= 0)
            continue;

        changed = true;
        debugLog(verbose, std::format("compacted workspace {} -> {}, moved {} windows", srcID, dstID, moved));
    }

    if (maybeFollowMovedActiveWorkspace(mapping))
        changed = true;

    int64_t maxOccupiedID = 0;
    for (const auto& window : g_pCompositor->m_windows) {
        if (!isManagedMappedWindow(window))
            continue;

        maxOccupiedID = std::max<int64_t>(maxOccupiedID, window->workspaceID());
    }

    const int64_t trailingID = maxOccupiedID > 0 ? maxOccupiedID + 1 : 1;
    PHLWORKSPACE  trailingWorkspace = nullptr;
    bool          trailingCreated   = false;
    if (ensureWorkspaceExists(trailingID, preferredMonitorID, true, trailingWorkspace, &trailingCreated) && trailingWorkspace && trailingCreated) {
        // Prevent the next-frame empty workspace cleanup race for the trailing placeholder.
        trailingWorkspace->setPersistent(true);
        changed = true;
        debugLog(verbose, std::format("created trailing workspace {}", trailingID));
    }

    for (const auto& workspace : g_pCompositor->getWorkspacesCopy()) {
        if (!shouldManageWorkspace(workspace))
            continue;

        const bool shouldBePersistent = workspace->m_id == trailingID;
        if (workspace->isPersistent() == shouldBePersistent)
            continue;

        workspace->setPersistent(shouldBePersistent);
        changed = true;
        debugLog(verbose, std::format("workspace {} persistent -> {}", workspace->m_id, shouldBePersistent ? "true" : "false"));
    }

    if (changed) {
        damageAllMonitors();
        debugLog(verbose, "topology changed and monitors damaged");
    }

    topologyHash = computeTopologyHash();
    return changed;
}
