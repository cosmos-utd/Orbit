# Reverse Engineering — Arc (Phase 0)

Status: **pass 1 (static + persisted-state evidence) complete; pass 2a (read-only live UI: menu inventory + window measurements) complete; pass 2b (interactive UI: shortcuts, animations, Command Bar, Split View creation) still blocked — see §6.**

Arc is a behavioral and visual reference only. This document records externally observable facts. No Arc code was decompiled or disassembled, and no Arc assets were copied. Evidence here comes from:

- bundle metadata (Info.plist, bundle layout, dynamic-linkage table via `otool -L`),
- Arc's public AppleScript dictionary (`Arc.sdef`, the scripting interface Arc publishes),
- the *shape* of Arc's on-disk application state for the tester's own profile. Only key names, value types and enum values are recorded. User content (URLs, titles, search queries, account data) is deliberately excluded.

Each fact below has an evidence ID (`E-xx`), which `ARC_FEATURE_MATRIX.md` refers to.

---

## 1. Test environment

| Field | Value | Evidence |
|---|---|---|
| Observation date | 2026-12-21 | — |
| Arc version | 1.174.3 (`BCNYCommitInfo` Release-91540, build date 25 Nov 2026) | E-01 |
| Embedded Chromium | 158.0.8127.89 (`ArcCore.framework` version) | E-02 |
| macOS | 26.4.1 (25E253) | `sw_vers` |
| Hardware | Apple Silicon (arm64) | `uname -m` |
| Display | 2560×1080 @ 60 Hz, external ultrawide, non-Retina (UI looks like 2560×1080 → 1× scale) | `system_profiler` |
| Appearance | macOS Dark mode | `defaults read -g AppleInterfaceStyle` |
| Arc theme | **unknown** — requires UI observation | — |
| Account state | Signed in (an auth `session` record exists) | E-10 |
| Spaces in profile | 1 Space, default profile, with a custom icon | E-05 |
| Sidebar mode / width | `anchored`, width `164` (points, persisted) | E-06 |
| Main window frame (persisted) | 1317×989 at (3, 61) | E-03 |
| Custom key bindings | none (`userOverrides: []`) | E-09 |
| Installed extensions | 5 extension directories in the Default Chromium profile | E-11 |

All facts are tied to Arc **1.174.3**. Do not mix in observations from other versions without labelling them.

---

## 2. Application architecture (observed from outside)

**E-02 / E-04: a native shell around an embedded Chromium framework.**

- `Arc.app/Contents/MacOS/Arc` (160 MB, universal) is a Swift app. It links **AppKit**, **SwiftUI**, the Swift runtime, **Lottie** (animations) and **Sparkle 2.9.4** (updates).
- Chromium ships as `Contents/Frameworks/ArcCore.framework` (490 MB). Its version scheme (`158.0.8127.89`, compatibility version `8127.0.89`) is Chromium's, and the shell links it directly.
- `ArcCore.framework/Helpers/` holds Chromium's standard multi-process helpers: `Browser Helper`, `(Renderer)`, `(GPU)`, `(Alerts)`, a second set prefixed `Aperitif` (probably a second, separately branded process set; purpose **unknown**), and `app_mode_loader` (Chromium's PWA/app-shim loader).
- Arc's `User Data/` directory is a **standard Chromium profile layout** (`Local State`, `Default/`, `Extensions`, `CertificateRevocation`, `OptGuide…`, etc.).
- Arc's own product state (sidebar, Spaces, windows, archive, link routing, command-bar ranking) lives **outside** Chromium's profile, in versioned JSON files (`Storable*.json`) in `~/Library/Application Support/Arc/`. Timestamped copies are taken on upgrades (`StorableSidebar.2026-11-04-….json`, etc.).
- Other bundled SDKs: Firebase (Auth, Firestore), CloudKit (sidebar sync), Sentry and Datadog (crash reporting and telemetry), LaunchDarkly (feature flags).

**What this means for Orbit (inference):** Arc treats Chromium as an embedded engine with its own native shell. It keeps the Chromium profile infrastructure (cookies, history, extensions, permissions) unchanged and keeps product state separately. This matches Orbit's preferred split: Orbit-owned workspace model outside Chromium, and Chromium subsystems reused. How Arc's shell talks to ArcCore (CEF-like API vs. a private embedding layer) is **unknown**, and finding out would require code analysis, which is out of scope.

---

## 3. Data model (from persisted state shape)

### 3.1 Sidebar items (E-05)

`StorableSidebar.json → sidebar.containers[]` is a flat, ID-keyed item table. Each item has:

```
id, parentID, childrenIds[], title?, createdAt, isUnread, originatingDevice,
data: one of { tab | list | itemContainer | splitView }
```

| `data` kind | Fields | Meaning (inferred) |
|---|---|---|
| `tab` | `savedURL`, `savedTitle`, `timeLastActiveAt`, `savedMuteStatus` | A saved tab (pinned or unpinned). The persisted URL and title let it restore without a live WebContents. |
| `list` | (empty payload) + `title`, `childrenIds` | A **folder**; nests via `parentID`/`childrenIds`. |
| `itemContainer` | `containerType: spaceItems(<spaceID>)` or `topApps(<profile>)` | Root containers: the Space's pinned and unpinned sections, and the per-profile **Favorites** ("topApps") grid. |
| `splitView` | `itemWidthFactors[]` (childID→fraction, e.g. 0.5), `layoutOrientation` (`horizontal` observed), `focusItemID`, `timeLastActiveAt` | **Split View is a sidebar item** that holds its panes as children, with a width fraction per pane and a focused pane. |

Observed counts in the test profile: 14 tabs, 3 folders, 3 containers, 1 split view.

### 3.2 Spaces (E-05)

```
Space { id, title, profile: {default: true} | <named profile>,
        containerIDs: ["pinned", <id>, "unpinned", <id>],
        customInfo: { iconType: { icon: <emoji/symbol> } , …theme? } }
```

- Each Space has exactly one **pinned** and one **unpinned** container (the "pinned above / today below" split).
- Each Space is **bound to a Chromium profile**. Favorites (`topApps`) are keyed by **profile**, not by Space, so Spaces on the same profile share Favorites (inference from container keying; confirm in the UI).
- `orderedSpaceIDs` holds the Space order.

### 3.3 Windows (E-06)

```
window { id, focusedSpaceID, sidebarWidth, sidebarMode, stayOnTop,
         expandedItems[], spacesWithCollapsedPinnedSections[],
         itemLastActiveDates[], itemCreatedDates[],
         style.standard.sidebarContext,
         contents { windowContents[], windowContentSidebarItemMap,
                    splitViewState { windowContentIDs[], focusedContentID } } }
```

- Sidebar width and mode are **per window**, with a global default (`sidebarViewPreferences`).
- Folder expansion and pinned-section collapse are **per window**, not stored on the item.
- Live web contents map to sidebar items through `windowContentSidebarItemMap`. A sidebar item can therefore exist without a live tab, and the reverse is also possible.

### 3.4 Other state

| File | Shape | Feature |
|---|---|---|
| `StorableArchive.json` (E-07) | `autoArchiveStartTime` | Auto-archive of unpinned tabs (the archive interval is a setting; value **unknown**) |
| `StorableArchiveItems.json` | (not inspected) | Archived-tab history |
| `StorableSessionRestorationData.json` (E-08) | item ID → `{windowID, contextID{normal/incognito, profile}}` | Session restore keyed by sidebar item |
| `StorableLinkRouting.json` (E-12) | `defaultDestination: littleArc(mostRecent)`, `rules[]` of `urlMatch` → `space(mostRecent)` | External links open in a "Little Arc" mini window by default. URL rules can route them to a Space ("Air Traffic Control"). |
| `StorableCommandBarAdditionalRanking.json` (E-13) | per profile: `recentlySwitchedToTabs`, `queriesToSelectedArchetype` (query → chosen result type), `typeTravelUsage` | Command Bar learns which result a query led to. Result types observed: `chromiumArchetype`, `searchWhatYouTyped`, `tab`, `topDomain`. |
| `StorableKeyBindings.json` (E-09) | `{userOverrides: [], version}` | Customizable shortcuts are supported and stored as overrides on top of defaults. |
| `StorableHome.json` | data sources, folder permissions | "Home"/media page feature |
| `TopBarColorCache` (prefs) | site hash → hex colour | Per-site toolbar tint is sampled and cached (inference: used for the site-coloured top bar/UI tinting) |

---

## 4. Scripting surface (E-14, `Arc.sdef`)

| Object | Properties / commands |
|---|---|
| application | `name`, `frontmost`, `version`, `make`, `count` |
| window | `id`, `name`, `index`, standard window flags, `active tab`, `active space`, `incognito`, `mode` (`normal`/`incognito`), `close` |
| tab | `id`, `title`, `URL` (rw), `loading`, `location` (`topApp` / `pinned` / `unpinned`), `select`, `go back`, `go forward`, `reload`, `stop`, `execute` (JavaScript) |
| space | `id`, `title`, `focus` |

The sdef confirms the three-tier tab model (Favorites / pinned / unpinned) as a first-class concept. Orbit should offer a comparable scripting/automation surface (P2).

---

## 4a. Live UI observation — pass 2a (read-only)

Method: the computer-use connector captured the main Arc window and the menu-bar structure in the background. Arc is a browser, so the connector grants it **read tier** only: screenshots and menu listing, with no clicks, typing or menu activation. Coordinates were converted with the connector's reported scale (100 capture units = 104 pt). The screenshots show the tester's personal pages, so they are **kept locally and not committed**. Only measurements derived from them are recorded here.

### E-15 Menu-bar inventory (Arc 1.174.3)

| Menu | Items (in order) |
|---|---|
| Arc | About Arc · Settings… · Share Arc · Set as Default Browser · Import from Another Browser… · (Update Available…) · Services · Privacy Policy · Hide Arc · Hide Other Windows · Show All · Sign Out · Quit Arc |
| File | New Tab… · New Window · **Blank Window** · New Incognito Window · **New Little Arc Window** · Restore Last Closed Tab · **Open Command Bar** · New Profile · New Easel · Close Window · **Archive Tab** · Share… · Capture… · Capture Full Page · Capture in Portrait Mode · Save Page As · Print |
| Edit | Undo/Redo (action-named, e.g. "Undo Archive Tab") · Cut · Copy · **Copy URL** · **Copy URL as Markdown** · **Copy URL as Quote** · Paste · Paste and Match Style · Delete · Select All · Find · (standard macOS text submenus) · AutoFill · Start Dictation… · Emoji & Symbols |
| View | Appearance ▸ · Show Sidebar · Show Toolbar · Collapse Pinned Tabs · Stop Loading · Refresh the Page · Force Refresh the Page · **Clear Cookies and Refresh** · **Clear Cache and Refresh** · **Add Split View** · **Close this Split Pane** · **Separate Page from Split View** · **Expand Current Split** · Zoom to Actual Size · Zoom In · Zoom Out · Cast · Developer ▸ · Enter Full Screen |
| Spaces | New Space… · Edit Theme… · Rename Space · Change Profile · Next Space · Previous Space · *(one entry per Space)* · Manage Spaces… |
| Tabs | New Tab… · Pin Tab · New Folder… · Next Tab · Previous Tab · **Reveal Tab in Sidebar** · **Clear Today** · **Reset all tabs in this Space** |
| Archive | Go Back · Go Forward · View History · View Archive… · Clear Archive |
| Extensions | *(one entry per installed extension)* · Add Extension… · Manage Extensions… |
| Window | Stay On Top · Minimize · Minimize All · Zoom · Zoom All · (macOS 26 tiling: Fill, Center, Move & Resize, Full Screen Tile, Remove Window from Set) · Open Library… · View Downloads… · View Easels… · View Media… · View Boosts… · Bring All to Front · Arrange in Front · *(window list)* |
| Help | (not listed) |

Findings (Confirmed):
- **Back/Forward are under "Archive"**, not History. Arc treats navigation history and the tab archive as one concept.
- "New Tab…" has an ellipsis because it opens the Command Bar rather than a blank page (Probable, consistent with the ellipsis convention; not observed directly).
- Split View has four first-class operations: add, close pane, separate page, and expand current split (maximise one pane temporarily).
- "Clear Today" and "Reset all tabs in this Space" make tab hygiene a menu-level workflow.
- Downloads, Easels, Media and Boosts live in a "Library" surface, not in separate windows.
- **Key equivalents are not exposed** through the connector's menu listing, so default shortcuts are **still unverified** (see §6).

### E-16 Main-window geometry (dark mode, 1× display)

| Element | Measurement | Confidence |
|---|---|---|
| Window | 1317×989 pt (matches persisted frame, E-03) | Confirmed |
| Sidebar width | 158 units ≈ **164 pt** (matches persisted `sidebarWidth: 164`, E-06) | Confirmed |
| Toolbar placement | **No separate toolbar.** Traffic lights, Back, Forward and "More options" sit in the top row of the sidebar. | Confirmed |
| Traffic lights | x = 12/34/56, y = 15; ≈15 pt hit boxes; standard AppKit buttons | Confirmed |
| Back / Forward / More buttons | 27×27 units ≈ **28×28 pt**, at y ≈ 9, right of the traffic lights | Confirmed |
| Address pill | Full sidebar width minus ≈8 pt insets; height ≈ 35 pt; shows **host only** (e.g. `example.com`), not the full URL | Confirmed |
| Favorites grid | Tiles 67×45 units ≈ **70×47 pt**, 2 columns at this width, 8 pt outer inset, ≈8 pt gutter; icon only, no label | Confirmed |
| Space header row | Space icon + name in muted text, ≈40 pt row | Confirmed |
| Sidebar row (tab/folder) | Full width, height 39 units ≈ **40 pt**; favicon ≈16 pt; title truncated with an ellipsis | Confirmed |
| Folder rows | Folder glyph tinted with the accent colour; folder titles **bolder** than tab titles | Probable (visual) |
| Pinned ↔ Today separator | Hairline divider with "+ New Tab" row directly beneath it | Confirmed |
| Selected tab | Lighter rounded-rect fill inset ≈8 pt from both sidebar edges, corner radius ≈8 pt | Probable (visual estimate) |
| Split View in sidebar | **One row shows both panes:** two favicons/titles side by side, separated by a divider | Confirmed |
| Pinned tab that has navigated away | Row shows `favicon / title`: a slash separates the pinned origin from the current page | Probable (meaning inferred) |
| Bottom bar | Library/archive button (≈32 pt) bottom-left, "+" (New Space menu, probable) bottom-right; update banner pill sits above it | Confirmed (placement) |
| Web content | Inset "card": the content sits ≈6–8 pt from the window edge with rounded corners (≈8–10 pt). The window background (theme colour) frames it. | Probable (visual estimate) |
| Typography | System font (SF Pro) rendering; ≈13 pt titles | Probable — font metrics need a native capture |
| Colours | Dark theme: deep blue-violet sidebar tint; translucency **unknown** | Uncertain — sample with Digital Color Meter during pass 2b |


---

## 5. Open questions and blocked work (superseded in part by §4a; §6 lists what remains)

Pass 2 needs live UI observation and could not be done in this session:

| Blocker | Effect | How to unblock |
|---|---|---|
| Screen Recording not granted to the terminal (`screencapture`: "could not create image from display") | No screenshots, no pixel measurements (tab height, padding, radii, colours, blur) | System Settings → Privacy & Security → Screen Recording → enable the terminal app |
| Accessibility not granted to `osascript` (error -1719) | Can't enumerate the menu bar or read its keyboard shortcuts, and can't drive UI interactions | System Settings → Privacy & Security → Accessibility → enable the terminal app |
| Computer-use tools not connected in this session; browsers are read-only tier anyway | Can't click or drag in Arc | Use the Accessibility + `screencapture` route above, or have the user perform the scripted interactions while capture runs |
| REA MCP server failed to connect | Not needed for this scope: native code analysis of Arc is off-limits by project rules | — |

Pass 2 still has to measure or confirm:

- Default keyboard shortcuts, taken from the live menu bar (authoritative, version-specific).
- Sidebar min/max width, resize behaviour, collapse/peek behaviour and its animation.
- Tab row height, icon size, typography (font family, size, weight), selected/hover colours, corner radii.
- Command Bar geometry, result grouping and ordering, and keyboard model.
- Split View creation paths, resize handle, max panes, vertical vs. horizontal orientation (`layoutOrientation` suggests both).
- Space switching gesture (two-finger swipe), its animation curve, and per-Space theming.
- Little Arc window behaviour; tab auto-archive interval options.
- Purpose of the `Aperitif` helper set.


---

## 6. Remaining pass 2b work (needs interaction)

Pass 2a showed that the computer-use connector **does work** but gives browsers read tier. Any step that drives Arc (clicks, key presses, menu activation, opening Settings) therefore has to be done **by the tester while capture runs**, or through Accessibility granted to a local script the tester runs themselves.

| Item | Method | Status |
|---|---|---|
| Default keyboard shortcuts | Tester opens Arc → Settings → Shortcuts (or holds ⌘ over the menus) and exports the list; record it here as E-17 | **Unverified** |
| Command Bar geometry and result grouping | Tester presses ⌘T / ⌘L while a screenshot is taken | Unverified |
| Split View creation, resize and limits | Tester performs; capture before and after | Unverified |
| Sidebar collapse, peek and animation timing | Screen recording at 60 fps, measure frame deltas | Unverified |
| Space switching gesture and animation | Screen recording | Unverified |
| Colours and translucency | Digital Color Meter on a native capture | Unverified |
| Little Arc window | Open a link from another app | Unverified |
| Auto-archive interval options | Settings screenshot | Unverified |

Pass 2b is **not** a Phase 0 exit blocker. The architecture decision does not depend on pixel values or shortcut bindings. Pass 2b **is** a blocker for P0 visual QA.
