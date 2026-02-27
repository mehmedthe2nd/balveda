# balveda

`balveda` is a Hyprland plugin that provides GNOME-style dynamic workspace behavior for numeric workspaces:

- Occupied workspaces are compacted to a contiguous sequence from `1..N`.
- Exactly one trailing empty workspace is ensured at `N+1` (or `1` when empty).
- Only the current trailing workspace is marked persistent.
- Active monitors follow remapped workspace IDs after compaction.

The manager reconciles on topology events and in a throttled `preRender` loop.

## Behavior

- Numeric workspaces only (`id > 0`).
- Special workspaces are ignored.
- Re-entrancy guarded reconcile loop.
- Async workspace creation with duplicate-create guard.
- Monitor damage/schedule after manager-driven topology mutation.

## Build

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

Produces: `build/balveda.so`.

## Install with hyprpm

From a git repo containing this project:

```bash
hyprpm add <repo-url>
hyprpm enable balveda
```

## Configuration

Use the plugin block in Hyprland config:

```ini
plugin {
    balveda {
        dynamic_workspaces = true
        dynamic_workspaces_interval_ms = 80
        dynamic_workspaces_log = false
    }
}
```

Config keys map to `plugin:balveda:*` internally.

## Notes

- Targeted at latest stable Hyprland plugin ABI.
