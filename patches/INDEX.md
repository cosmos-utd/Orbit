# Patch and override index

Every file in `patches/` and `chromium_src/` must have a row here. `tools/patches.py verify` enforces this, and CI runs it. The first cell is the exact patch file name, or `chromium_src/<path>` for overrides.

| Name | Tier | Reason | Upstreamable? | Issue |
|---|---|---|---|---|

## Planned for P-1 (not yet written: needs a Chromium checkout)

These are listed so the expected patch budget is visible. Each moves into the table above when it is created.

| Upstream file | Why | Could avoid if… |
|---|---|---|
| `BUILD.gn` (root) | Add `//orbit` to the root deps so GN loads the overlay | GN gains a dotfile-level extra-root setting |
| `chrome/browser/ui/views/frame/browser_view_layout.cc` | Reserve a leading-edge sidebar slot | Upstream adds a generic side-region hook |
| `chrome/browser/ui/views/frame/browser_view.cc` | Construct the Orbit sidebar; hide the horizontal tab strip | As above, or the upstream vertical-tabs feature (status unknown) |
| `chrome/browser/ui/views/frame/browser_frame_mac.mm` | Move the traffic lights into the sidebar | `NativeWidgetMac` exposes the button offset |
| `chrome/browser/ui/cocoa/main_menu_builder.mm` | Spaces / Tabs / Archive menus | — |
| `chrome/app/chrome_command_ids.h` | Orbit command IDs | Command IDs registered from overlay |
