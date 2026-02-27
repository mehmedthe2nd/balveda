# Balveda: Dynamic Workspace Manager (Ground-Up Spec)

## Goal
Implement dynamic workspace management like GNOME-style trailing workspace behavior:
- Keep exactly one empty trailing workspace after the last occupied workspace.
- Fill gaps between occupied workspaces by compacting IDs (`1..N`).
- Follow active monitor workspace when workspace IDs are remapped.
- Keep overview in sync when workspace topology changes.

This is written so another bot can implement it from scratch in a Hyprland plugin codebase.

## Required Behavior
1. Only manage numeric non-special workspaces (`id > 0`, not special).
2. Detect occupied workspaces from mapped windows.
3. Compact occupied workspace IDs to contiguous sequence starting at 1.
4. Ensure one trailing workspace exists at `maxOccupied + 1` (or `1` if none occupied).
5. Make only the current trailing workspace persistent.
6. Unpersist older placeholder workspaces so compositor can delete empties.
7. Reconcile periodically and on topology changes, but avoid per-frame heavy work.
8. Avoid re-entrant reconcile loops.
9. Sync overview state immediately when manager mutates topology.

## Suggested Files
- `workspace_manager.hpp`
- `workspace_manager.cpp`

Optional integration points:
- `main.cpp` for lifecycle + config keys
- `config.hpp` for runtime config fields
- `overview.hpp/.cpp` for `requestWorkspaceSync()` call path

## Config Keys
Add plugin config keys:
- `dynamic_workspaces` (bool, default `false`)
- `dynamic_workspaces_interval_ms` (int, default `80`, min `16`)
- `dynamic_workspaces_log` (bool, default `false`)

Internal config fields:
- `dynamicWorkspaces`
- `dynamicWorkspacesIntervalMs`
- `dynamicWorkspacesLog`

## Core Class Shape
Use this structure:

```cpp
class CWorkspaceManager {
public:
  CWorkspaceManager();
  ~CWorkspaceManager();
  bool ready = false;

private:
  void onPreRender();
  void onTopologyChanged();
  void onConfigReloaded();

  bool isEnabled() const;
  bool shouldManageWorkspaceID(int64_t id) const;
  bool shouldManageWorkspace(const PHLWORKSPACE& ws) const;
  PHLMONITOR focusedMonitor() const;
  MONITORID fallbackMonitorID() const;
  size_t computeTopologyHash() const;
  void damageAllMonitors() const;

  bool reconcile();
  bool ensureWorkspaceExists(int64_t id, MONITORID preferredMonitorID,
                             bool createdEmpty, PHLWORKSPACE& outWorkspace,
                             bool* outCreated = nullptr);
  int moveWorkspaceWindows(const PHLWORKSPACE& src,
                           const PHLWORKSPACE& dst) const;
  bool maybeFollowMovedActiveWorkspace(
      const std::vector<std::pair<int64_t, int64_t>>& mapping) const;

  bool dirty = true;
  bool reconciling = false;
  size_t topologyHash = 0;
  std::chrono::steady_clock::time_point lastRunAt{};
  std::unordered_set<int64_t> pendingWorkspaceCreates;
};
```

## Hooking Model
Hook these events:
- `preRender` -> `onPreRender()`
- `createWorkspace` -> mark dirty
- `destroyWorkspace` -> mark dirty
- `moveWorkspace` -> mark dirty
- `monitorAdded` -> mark dirty
- `monitorRemoved` -> mark dirty
- `configReloaded` -> mark dirty + reset topology hash

Guard conditions in `onPreRender()`:
1. manager ready
2. feature enabled
3. skip while overview is open (optional but recommended for stability)
4. topology hash changed OR dirty flag set
5. interval gate (`dynamic_workspaces_interval_ms`)

## Topology Hash
Compute a hash from:
- monitor IDs and active workspace IDs
- managed workspace IDs + monitor assignment
- mapped windows + their workspace ID + monitor

Purpose:
- cheap change detection without always running full reconcile logic.

## Reconcile Algorithm
Use this exact order:

1. Collect occupied workspace IDs from mapped windows (managed only).
2. Sort occupied IDs ascending.
3. For each occupied `srcID` at sorted index `i`, compute `dstID = i + 1`.
4. If `srcID != dstID`:
   - Ensure destination workspace exists.
   - Move windows from `src` to `dst`.
   - Record mapping `(srcID, dstID)`.
5. Follow active monitor workspace based on mapping.
6. Recompute `maxOccupiedID` from mapped windows.
7. Ensure trailing workspace exists at `maxOccupiedID + 1` (or `1` if none).
8. Persistence policy:
   - trailing workspace: `persistent = true`
   - all other managed workspaces: `persistent = false`
9. If changed, damage monitors and schedule frames.

## Workspace Creation Rules
Implement `ensureWorkspaceExists(...)` with:
- preferred monitor fallback chain:
  1. preferred monitor
  2. focused monitor
  3. first available monitor
- avoid duplicate async creates:
  - keep `pendingWorkspaceCreates` set
- do async create via event loop (`doLater`)
- when create finishes:
  - erase pending ID
  - set manager dirty
  - reset topology hash
  - optionally log

For non-empty placeholder creation, try persistent-workspace path first, then fallback to compositor create if needed.

## Active Workspace Follow
After remap, for each monitor:
- if active workspace ID was moved, switch monitor to mapped destination workspace
- avoid switching if destination is missing or unchanged

## Overview Sync Contract
If overview exists and manager changed topology, request overview sync:
- expose `COverview::requestWorkspaceSync()`
- call it after manager-driven mutations or from shared topology hooks
- ensure overview updates add/remove without close/reopen

If overview cannot be touched directly, at minimum:
- damage monitor(s)
- schedule frame(s)
- ensure overview has a periodic topology check fallback

## Lifecycle Integration
In plugin init:
- create manager only after hooks/config are initialized

In plugin exit:
- reset manager before global teardown

## Safety Guards
- Re-entrancy guard (`reconciling`)
- Interval gate to avoid thrash
- Skip special/non-positive workspaces
- Do not move unmapped windows
- No destructive resets (`reset --hard`, etc.)

## Acceptance Criteria
1. Creating a window on high workspace ID compacts gaps to `1..N`.
2. One empty workspace always exists after last occupied.
3. Older empty placeholders are not sticky forever.
4. Active monitor follows remapped workspace automatically.
5. Overview reflects add/remove while open.
6. No crash on rapid workspace churn.
7. No infinite reconcile loop.

## Manual Test Plan
1. Enable manager config.
2. Open windows on `1`, `3`, `7`; verify compaction to contiguous IDs.
3. Close windows in middle; verify gap fill.
4. Confirm exactly one trailing empty workspace remains.
5. Toggle overview and create/close workspaces while open; verify live sync.
6. Test multi-monitor active workspace follow behavior.
7. Stress with rapid open/close/move and verify no stutter loops/crash.

## Minimal Bot Prompt (Copy/Paste)
Use this with another bot:

```text
Implement a Hyprland dynamic workspace manager with:
1) workspace compaction to contiguous IDs from 1 based on mapped windows,
2) exactly one persistent trailing empty workspace after last occupied,
3) unpersist old placeholders,
4) active monitor follow on remap,
5) reconcile on topology events + throttled preRender polling,
6) async workspace creation with duplicate-create guard,
7) overview sync notification when topology changes.

Add config keys:
- dynamic_workspaces (bool, default false)
- dynamic_workspaces_interval_ms (int, default 80, min 16)
- dynamic_workspaces_log (bool, default false)

Do not remove existing overview features. Add tests/manual verification steps.
```
