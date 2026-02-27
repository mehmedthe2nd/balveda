#pragma once

#include <chrono>
#include <cstdint>
#include <utility>
#include <vector>

#include <hyprland/src/plugins/PluginAPI.hpp>

namespace balveda {

class CWorkspaceManager {
  public:
    CWorkspaceManager()  = default;
    ~CWorkspaceManager() = default;

    void onPreRender();
    void onTopologyChanged();
    void onConfigReloaded();

    bool ready = false;

  private:
    bool isEnabled() const;
    bool shouldManageWorkspaceID(int64_t id) const;
    bool shouldManageWorkspace(const PHLWORKSPACE& ws) const;
    MONITORID activeMonitorID() const;
    MONITORID fallbackMonitorID() const;
    size_t computeTopologyHash() const;
    void damageAllMonitors() const;

    bool reconcile();
    bool ensureWorkspaceExists(int64_t id, MONITORID preferredMonitorID, bool createdEmpty, PHLWORKSPACE& outWorkspace, bool* outCreated = nullptr);
    int  moveAllWindows(const PHLWORKSPACE& src, const PHLWORKSPACE& dst) const;
    bool maybeFollowMovedActiveWorkspace(const std::vector<std::pair<int64_t, int64_t>>& mapping) const;

    bool                                   dirty = true;
    bool                                   reconciling = false;
    size_t                                 topologyHash = 0;
    std::chrono::steady_clock::time_point lastRunAt{};
};

} // namespace balveda
