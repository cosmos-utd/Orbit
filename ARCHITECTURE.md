# Orbit Architecture

Status: **Phase 0: proposed architecture.** The decision record is [ADR-001](docs/adr/ADR-001-browser-foundation.md) (Chromium-derived browser with an isolated overlay). Nothing here is implemented yet. P-1 will validate it.

## 1. Layering

```
┌──────────────────────────────────────────────────────────────────┐
│ Orbit UI (Views)    Sidebar · Command Bar · Split View · Spaces  │  orbit/browser/ui/
├──────────────────────────────────────────────────────────────────┤
│ Orbit services      WorkspaceService (per Profile, KeyedService) │  orbit/browser/workspace/
│                     CommandBarProvider · ArchiveService          │
│                     Persistence (orbit_workspace.db / JSON)      │
├──────────────────────────────────────────────────────────────────┤
│ Chromium browser    Browser · TabStripModel · Profile · Session  │  upstream (unmodified
│ layer               restore · Extensions · Permissions · DevTools │  where possible)
├──────────────────────────────────────────────────────────────────┤
│ Content / Blink / sandboxed renderers · GPU · Network service     │  upstream (never patched
│                                                                  │  for product features)
└──────────────────────────────────────────────────────────────────┘
```

**Rule:** Orbit product code lives in the browser process UI and services layers only. Orbit never patches content/, Blink, the sandbox or the network service for product features.

## 2. Workspace model

The model is derived from Arc's observed state shape (REVERSE_ENGINEERING §3) and reimplemented independently.

```
Profile ─┬─ WorkspaceService
         │    ├─ Space[]            {id, title, icon, theme, profile_ref}
         │    │    ├─ pinned: Item tree
         │    │    └─ today:  Item list  (auto-archives)
         │    ├─ Favorites: Item[]  (per profile, shared across that profile's Spaces)
         │    └─ Archive: ArchivedItem[]
         │
Item = Tab {saved_url, saved_title, live: optional<TabHandle>}
     | Folder {title, children: Item[]}
     | SplitGroup {panes: Tab[], fractions[], orientation, focused}

Window ─ {focused_space, sidebar_width, sidebar_mode, expanded_folders, collapsed_pinned}
```

Key properties:

- **Sidebar items are not tabs.** An item can be *unloaded*: it has a saved URL and no WebContents. Selecting it creates or attaches a live tab. This matches Arc's `windowContentSidebarItemMap` separation and gives Orbit cheap memory use for big pinned sets.
- **Live tabs stay in Chrome's `TabStripModel`.** This keeps the `chrome.tabs` extension API, session restore, DevTools, task manager and permission UI correct. The tab strip itself is hidden.
- **Spaces → TabStripModel mapping** is the main open design question; P-1 measures both options:
  - (a) one `TabStripModel` per window with all live tabs, and the sidebar filtering by Space;
  - (b) live tabs of inactive Spaces are detached into a parking store.

  Preferred: (a), because it keeps extension semantics simple.
- **Per-window state** (focused Space, width, expansion) is kept separately from the item tree, as Arc does.
- **Persistence:** Orbit's own store sits in the profile directory (`Orbit Workspace` SQLite via `sql::Database`, or versioned JSON). The format is versioned with migrations. Chromium session restore stays authoritative for live-tab navigation stacks. Orbit's store is authoritative for organisation.

## 3. UI components

| Component | Implementation | Replaces/hooks |
|---|---|---|
| Sidebar (vertical tabs, favorites grid, Space header, pinned/today) | `views::View` tree in `BrowserView` leading edge | Horizontal `TabStrip` hidden (patch); `BrowserViewLayout` gets a sidebar slot (patch) |
| Window controls in the sidebar | `BrowserFrameMac` traffic-light offset | Small patch or `chromium_src` override |
| Address pill | Orbit view; the full omnibox runs inside the Command Bar | Reuses `OmniboxView`/`AutocompleteController` |
| Command Bar | Floating Views bubble; providers: Chromium `AutocompleteController` + Orbit providers (open tabs, Spaces, commands) | No patch; composition |
| Split View | Multiple `ContentsWebView` in a custom `ContentsLayout` region | Investigate upstream Chromium's own split-view work first (**unknown status, check at P-1**) |
| Web content card | Rounded clip + inset on the contents container | `chromium_src` or patch on contents layout |
| Themes | Orbit design tokens → `ui::ColorProvider` mixers | Color mixer registration (no patch) |
| Menus | `main_menu_builder.mm` additions | Patch (Mac menu) or override |
| Settings | Orbit WebUI page at `chrome://orbit-settings` plus existing `chrome://settings` | WebUI registration |

## 4. Design tokens

All visual constants come from `orbit/browser/ui/tokens/` (one source, exported to C++ `constexpr` and ColorProvider ids). The initial values are seeded from E-16 measurements: sidebar 164 pt, row 40 pt, controls 28 pt, insets 8 pt, favorites tile ≈70×47 pt, content-card inset 6–8 pt and radius 8–10 pt. Orbit's own palette replaces Arc's colours from Phase 3 onward. One-off pixel values in view code are a review blocker.

## 5. Platform abstraction

macOS-specific code sits behind small interfaces in `orbit/browser/platform/`: window chrome (traffic lights, vibrancy), menus, swipe gestures (Space switching), notifications and app lifecycle. Each has a `_mac.mm` implementation now and a `_win.cc` stub. Shared logic (workspace model, Command Bar, persistence) has no platform includes.

## 6. Repository layout (proposed)

```
orbit/                     ← this repo
  build/                   GN args, fetch/sync scripts, Chromium pin (CHROMIUM_VERSION)
  browser/                 Orbit browser-process code (workspace, ui, platform)
  chromium_src/            include-path overrides of upstream files
  patches/                 numbered .patch files (tracked, counted by CI)
  app/                     branding, icons (Orbit-original), Info.plist overrides
  test/                    unit, browser_tests, interactive_ui_tests, pixel baselines
  docs/                    ADRs, design tokens, reverse-engineering evidence
  tools/                   patch apply/refresh/verify, upgrade bot
```

Checkout layout: `orbit-src/src/` (upstream Chromium) with `orbit-src/src/orbit` → this repo, via a gclient `custom_deps` entry.

## 7. Testing

- **Unit** (`orbit_unittests`): workspace model, persistence migrations, Command Bar ranking.
- **Browser tests** (`orbit_browser_tests`): tab ↔ item mapping, extensions seeing correct `chrome.tabs`, session restore.
- **Interactive UI tests**: keyboard shortcuts, drag-and-drop, focus.
- **Pixel tests**: Views pixel-test infrastructure, compared against Orbit baselines (not Arc screenshots).
- **Upgrade tests**: CI rebuilds on each new Chromium Stable and reports patch conflicts and test deltas.

## 8. Known unknowns

See [ROADMAP.md §Known unknowns](ROADMAP.md#known-unknowns).
