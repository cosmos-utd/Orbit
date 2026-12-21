# Arc Feature Matrix

Reference: Arc **1.174.3** (Chromium 158.0.8127.89), macOS 26.4.1, arm64, dark mode, 2560×1080 @1×. Observed 2026-12-21.
Evidence IDs (`E-xx`) are defined in `REVERSE_ENGINEERING.md`.

Confidence: **Confirmed** = directly observed in persisted state or the published interface · **Probable** = strong inference from structure · **Uncertain** = needs UI observation.

Pass 1 covered structure and state. Pass 2a (read-only live UI, E-15/E-16) added menu inventory and geometry. Animation and Shortcut columns stay `TBD (pass 2b)`. Screenshots contain personal browsing data and are kept locally, not committed (see REVERSE_ENGINEERING §4a).

| # | Feature | State | Trigger | Result | Dimensions | Visual Behavior | Animation | Shortcut | Screenshot | Arc Version | Confidence | Notes |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | Sidebar | Default window | — | Vertical sidebar, mode `anchored`; hosts window controls + nav buttons (no toolbar) | width 164 pt (persisted + measured, E-16) | Row 40 pt, controls 28 pt | TBD | TBD | TBD | 1.174.3 | Confirmed (E-06) | Width and mode are per window, with a global default |
| 2 | Sidebar resize | Anchored | Drag edge | Width persists per window | min/max TBD | TBD | TBD | — | TBD | 1.174.3 | Probable (E-06) | |
| 3 | Sidebar collapse | Anchored | Toggle | Other `sidebarMode` values exist (e.g. hidden/overlay) | — | TBD | TBD | TBD | TBD | 1.174.3 | Uncertain | Only `anchored` seen so far |
| 4 | Favorites (top apps) | Any Space | Add tab to Favorites | Tab goes into the `topApps` container | tiles ≈70×47 pt, 2 columns at 164 pt, 8 pt inset/gutter (E-16) | Icon-only grid | TBD | TBD | TBD | 1.174.3 | Confirmed (E-05, E-14) | Keyed by **profile**; shared across Spaces on that profile (probable) |
| 5 | Pinned tabs | Space | Pin tab | Tab moves to the Space's `pinned` container | TBD | TBD | TBD | TBD | TBD | 1.174.3 | Confirmed (E-05, E-14) | |
| 6 | Unpinned ("today") tabs | Space | New tab | Tab goes into the `unpinned` container | TBD | TBD | TBD | TBD | TBD | 1.174.3 | Confirmed (E-05) | Auto-archived after an interval (E-07) |
| 7 | Saved-tab restore | Pinned tab, not loaded | Click | Loads from `savedURL`/`savedTitle` | — | TBD | — | — | — | 1.174.3 | Probable (E-05, E-06) | Sidebar item exists separately from live WebContents |
| 8 | Spaces | Window | Create Space | Space with pinned + unpinned containers, icon, profile binding | — | TBD (theme) | TBD | TBD | TBD | 1.174.3 | Confirmed (E-05) | Ordered by `orderedSpaceIDs` |
| 9 | Space switching | ≥2 Spaces | Switch | `focusedSpaceID` per window | — | TBD | TBD | TBD | TBD | 1.174.3 | Confirmed (state) / Uncertain (UI) | Scriptable via `focus` (E-14) |
| 10 | Space ↔ profile | Space | Assign profile | Each Space references a Chromium profile | — | — | — | — | — | 1.174.3 | Confirmed (E-05, E-08) | Session context stores profile + normal/incognito |
| 11 | Folders | Space | New folder | `list` item, nestable via parentID/childrenIds | TBD | TBD | TBD | TBD | TBD | 1.174.3 | Confirmed (E-05) | Expansion state is per window (`expandedItems`) |
| 12 | Collapse pinned section | Space | Toggle | `spacesWithCollapsedPinnedSections` per window | — | TBD | TBD | — | TBD | 1.174.3 | Confirmed (E-06) | |
| 13 | Split View | ≥2 tabs | View ▸ Add Split View | `splitView` sidebar item with child panes; ops: add, close pane, separate page, expand current split (E-15) | width fraction per pane (0.5 observed) | One sidebar row showing both panes with a divider (E-16) | TBD | TBD | TBD | 1.174.3 | Confirmed (E-05, E-06) | `layoutOrientation` `horizontal` observed; vertical probable; focused pane tracked |
| 14 | Command Bar | Any | Open | Mixed results; learns query → chosen result type | TBD | TBD | TBD | TBD | TBD | 1.174.3 | Confirmed (E-13) | Result types: chromium suggestions, search, open tab, top domain; also tracks recently switched tabs |
| 15 | Link routing / Little Arc | External link opened | OS opens URL | Default destination is a Little Arc mini window; URL rules route to a Space | Little Arc size persisted (1710×1050 observed) | TBD | TBD | TBD | TBD | 1.174.3 | Confirmed (E-12) | |
| 16 | Auto-archive | Unpinned tabs | Time passes | Tabs move to the archive | — | — | — | — | — | 1.174.3 | Confirmed (E-07) | Interval TBD |
| 17 | Session restore | Relaunch | Quit / reopen | Item → window/context mapping restored | — | — | — | — | — | 1.174.3 | Confirmed (E-08) | `NSQuitAlwaysKeepsWindows = 1` |
| 18 | Custom shortcuts | Settings | Rebind | Stored as `userOverrides` | — | — | — | — | — | 1.174.3 | Confirmed (E-09) | Default bindings TBD (menu bar, pass 2) |
| 19 | Site colour tinting | Visit site | Page loads | Top-bar colour sampled and cached per site | — | TBD | TBD | — | TBD | 1.174.3 | Probable (prefs `TopBarColorCache`) | |
| 20 | Incognito window | Any | New incognito | Window `mode` = incognito | — | TBD | — | TBD | TBD | 1.174.3 | Confirmed (E-14) | |
| 21 | Extensions | Profile | Install | Standard Chromium extension store in profile | — | — | — | — | — | 1.174.3 | Confirmed (E-11) | Chromium extension infra reused |
| 22 | Scripting | AppleScript | Script | Windows/tabs/spaces exposed; JS execution in a tab | — | — | — | — | — | 1.174.3 | Confirmed (E-14) | |
| 23 | Picture-in-Picture, media controls, Boosts, Easel, Ask Arc, Capture | — | — | Feature bundles present | — | — | — | — | — | 1.174.3 | Confirmed (bundle names) | Out of scope for P0 |
| 24 | Sync | Signed in | — | Sidebar synced via CloudKit (+ Firebase state) | — | — | — | — | — | 1.174.3 | Confirmed (E-05) | Security-sensitive; defer for Orbit |
| 25 | Address pill | Any tab | — | Shows **host only** at the top of the sidebar | ≈35 pt tall, full width − 8 pt insets | Rounded pill, muted fill | TBD | TBD | local | 1.174.3 | Confirmed (E-16) | Full URL presumably shown on focus/Command Bar — unverified |
| 26 | Back/Forward placement | Any | Menu | Back/Forward live under the **Archive** menu, next to History and Archive | 28×28 pt buttons in sidebar top row | — | — | TBD | local | 1.174.3 | Confirmed (E-15, E-16) | History and archive are presented as one concept |
| 27 | Copy URL variants | Any tab | Edit menu | Copy URL / as Markdown / as Quote | — | — | — | TBD | — | 1.174.3 | Confirmed (E-15) | Cheap, high-value; P1 for Orbit |
| 28 | Tab hygiene | Space | Tabs menu | Clear Today; Reset all tabs in this Space; Reveal Tab in Sidebar | — | — | TBD | TBD | — | 1.174.3 | Confirmed (E-15) | "Reset" presumably reloads pinned tabs to saved URL — unverified |
| 29 | Archive Tab (close) | Tab | File ▸ Archive Tab | Closing a tab = archiving it; undo is named "Undo Archive Tab" | — | — | TBD | TBD | — | 1.174.3 | Confirmed (E-15) | Orbit: closing should be reversible via undo |
| 30 | Pinned tab navigated away | Pinned tab, URL ≠ saved | Navigate | Row renders `favicon / current title` | 40 pt row | Slash separator | — | — | local | 1.174.3 | Probable (E-16) | Reset-to-saved-URL behaviour unverified |
| 31 | Web content inset | Any | — | Page rendered as a rounded card inside a theme-coloured frame | ≈6–8 pt inset, ≈8–10 pt radius | Theme frame | — | — | local | 1.174.3 | Probable (E-16) | Measure precisely in pass 2b |
| 32 | Blank Window / Little Arc | Any | File menu | Distinct window kinds: normal, blank, incognito, Little Arc | Little Arc 1710×1050 persisted (E-12) | TBD | TBD | TBD | — | 1.174.3 | Confirmed (E-15) | |
| 33 | Library | Any | Window ▸ Open Library… | Downloads, Easels, Media, Boosts consolidated | — | TBD | TBD | TBD | — | 1.174.3 | Confirmed (E-15) | Orbit P1: downloads surface |
| 34 | Clear cookies/cache and refresh | Tab | View menu | One-step per-site reset | — | — | — | TBD | — | 1.174.3 | Confirmed (E-15) | Uses Chromium BrowsingDataRemover in Orbit |
