# Roadmap

## Phase 0: Reverse engineering and architecture (current)

| Exit criterion | Status |
|---|---|
| Major Arc workflows documented | **Done (structure, state, menus, geometry).** Shortcuts and animations are pending (pass 2b, needs tester interaction) |
| Architecture options evaluated | Done: [ADR-001](docs/adr/ADR-001-browser-foundation.md) |
| Chromium update strategy and patch philosophy | Done: [UPSTREAM_STRATEGY.md](UPSTREAM_STRATEGY.md) |
| macOS integration strategy | Done at design level (ARCHITECTURE §3, §5); validated in P-1 |
| Extension compatibility implications | Done (ADR-001: full compatibility because live tabs stay in `TabStripModel`) |
| Major security risks identified | Done: [SECURITY_MODEL.md](SECURITY_MODEL.md) |
| P-1 concrete plan | Done (below) |
| Unresolved questions listed | Done (below) |

### Phase 0 verdict: **GO** for P-1 on Option B (Chromium-derived browser with an isolated overlay)

Reasons:

- It is the only option that gives full extension compatibility, native DevTools, profiles and permissions, and same-day security releases.
- Arc's externally observed design (an embedded Chromium with an unchanged profile layout and product state held separately) shows that the workspace model can sit beside Chromium's own models rather than replace them.

The GO is limited to P-1. P0 needs the P-1 validation report.

## P-1: Technical proof (in progress)

**Done (2026-12-21):** Chromium pin (159.0.8154.113), `tools/check_env.py`, `tools/sync.py`, `tools/patches.py` (apply / refresh / stats / verify), GN skeleton, CI for tooling, and the Chromium-independent workspace model (Spaces, pinned/Today, folders, splits, Favorites, archive/restore, auto-archive) with 18 tests.

**Blocked:** steps 1–11 below need a machine with full Xcode and ≥ 150 GiB free disk. The maintainer Mac has 30 GiB free and Command Line Tools only (`tools/check_env.py`).

Goal: prove the architecture, not the visuals.

| # | Deliverable | How |
|---|---|---|
| 1 | Pinned Chromium checkout and reproducible fetch | `build/CHROMIUM_VERSION`, `tools/sync.py`; document disk/RAM/time |
| 2 | `Orbit.app` builds from upstream + overlay | GN `orbit` branding; `is_component_build=false` release config |
| 3 | Horizontal tab strip hidden; sidebar slot in `BrowserView` | Count patches (target ≤ 10 files) |
| 4 | Sidebar lists real tabs; click switches; ≥3 pages open | Views list bound to `TabStripModel` observer |
| 5 | URL entry, back/forward/reload | Reuse omnibox and commands |
| 6 | Tab state persists across restart | Chromium session restore, plus a minimal Orbit store holding one Space and pinned flag |
| 7 | DevTools opens and docks | Upstream |
| 8 | Extension loads (unpacked) and `chrome.tabs.query` returns sidebar-visible tabs | browser_test |
| 9 | Packaged, ad-hoc-signed `.app` runs on a clean macOS account | `chrome/installer/mac` |
| 10 | Rebase rehearsal: move pin to next Stable, record conflicts and hours | UPSTREAM_STRATEGY metrics |
| 11 | P-1 validation report | Answer the 10 questions in brief §30; GO/NO-GO for P0 |

Effort estimate (uncertain): 3–5 engineer-weeks, most of it in build setup and BrowserView layout. Hardware: Apple Silicon, ≥ 32 GB RAM, ≥ 200 GB free disk recommended.

## P0: Essential (after P-1 GO)

Vertical sidebar · real tab management · pinned tabs · Favorites · Spaces (with switching and per-Space theme) · address pill + Command Bar · keyboard shortcuts (bindings taken from pass 2b) · persistent sessions and workspace restore · archive (closing = archiving, undoable) · design token system v1.

## P1: Important

Folders and nesting · Split View (add / close pane / separate / expand; drag between panes) · drag-and-drop everywhere · sidebar resize, collapse and peek · themes · tab previews · settings page · Space customization · Copy URL variants · Clear Today / Reset Space · downloads Library.

## P2: Advanced

Multiple profiles bound to Spaces · full extension management UI · advanced window management (Little-Arc-style mini window, link routing rules) · customizable shortcuts · scripting surface · Orbit-original features.

## Milestones

| M | Content | Gate |
|---|---|---|
| M0 | Phase 0 docs | This commit |
| M1 | P-1 proof + validation report | P0 GO |
| M2 | P0 alpha (internal) | Daily-drivable by maintainers |
| M3 | P1 beta (public dev builds) | Visual QA against references |
| M4 | Orbit identity pass (own design language) | Phase 3 |

## Major engineering risks

1. **Build and contributor cost.** Chromium builds exclude casual contributors. Mitigation: CI dev builds, plus documented remote build options (**unverified availability** of remote execution for third parties).
2. **BrowserView patch churn.** Chrome's top-chrome code changes often. Mitigation: keep the hooks narrow and propose upstream hooks.
3. **Native macOS feel under Views.** Vibrancy, traffic-light placement and gesture fidelity may need frame patches.
4. **Spaces ↔ TabStripModel mapping.** Extension semantics and memory use with many tabs.
5. **Chrome Web Store and Google services** for third-party Chromium builds (sync and some APIs are unavailable). Document the limits.
6. **Single-maintainer security response** within 72 h. Needs automation and more maintainers.
7. **Trademark and design distance from Arc.** Orbit must diverge visually by Phase 3.

## Known unknowns

- Exact default Arc keyboard shortcuts in 1.174.3 (pass 2b).
- Arc animation durations and curves, sidebar min/max width, collapse/peek behaviour.
- Command Bar result grouping and ordering in the UI (storage shows result types: E-13).
- Arc's Split View pane limit and vertical-orientation UI.
- Purpose of Arc's `Aperitif` helper set (not needed for Orbit).
- Current state of upstream Chromium vertical-tabs and split-view features, and whether Orbit can build on them.
- Current CEF extension support level (relevant only if ADR-001 is reversed).
- Real build time, disk use and patch count for Orbit's first rebase (P-1 measures these).
- Licensing and terms for Chrome Web Store installs in a third-party Chromium browser.
