# ADR-001: Browser foundation

- **Status:** Accepted for P-1 (technical proof). Re-evaluated at the P-1 exit review.
- **Date:** 2026-12-21
- **Decision:** **Option B: a Chromium-derived browser with an isolated Orbit overlay** (a source tree layered on a pinned upstream Chromium, plus a small, tracked patch set).
- **Verdict:** **GO** for P-1 implementation. **No GO** yet for P0 product work. That waits for the P-1 validation report.

## Context

Orbit must be a real Chromium browser that:

- gets Arc-level control over tab organisation (a sidebar that owns tab state, Spaces, Split View),
- keeps Chrome extension compatibility,
- takes Chromium security releases quickly.

Arc's own approach shows the same split from outside (REVERSE_ENGINEERING §2, E-02/E-04). Arc ships Chromium 158 as an embedded framework (`ArcCore.framework`), uses a native Swift/AppKit shell, keeps product state in its own JSON stores outside the Chromium profile, and leaves the Chromium profile layout unchanged. How Arc's embedding layer is built is unknown, and it is not ours to copy.

## Options considered

### Option A: Chromium Embedded Framework (CEF)

Orbit would own the app (Swift/AppKit, or CEF Views) and host one `CefBrowserView` per tab.

| | |
|---|---|
| Advantages | Zero Chromium patches; binary distributions available (no Chromium checkout needed for contributors); clean embedding API; fast first prototype; mature macOS support; BSD licence. |
| Disadvantages | **Extensions.** Chrome-style extension APIs (`chrome.tabs`, `chrome.windows`, action popups, side panels) assume Chrome's `Browser`/`TabStripModel`. Browsers hosted by Orbit in its own window model are not Chrome tabs, so extension APIs see a partial or wrong world. CEF's own extension support has historically been incomplete and is tied to its runtime style (**verify against the current CEF release at P-1 kickoff**). Profiles, permission prompts, autofill, password manager, sync, the downloads UI, the PDF viewer and DevTools docking all need re-hosting or reimplementation. CEF lags Chromium Stable by days to weeks, so Orbit depends on a third party for security releases. |
| Security | Good process model (the Chromium sandbox is kept). But Orbit would have to rebuild security UI itself: permission bubbles, certificate errors, Safe Browsing interstitials and the extension-permission UI. That is the area §14 of the brief says not to invent. |
| Patch burden | ~0 Chromium patches, but a large body of reimplemented browser features. |
| macOS integration | Excellent: native AppKit shell with full control. |
| Windows | CEF is cross-platform; a Win32 or WinUI shell would be separate work. |

### Option B: Chromium-derived browser with an Orbit overlay (chosen)

Pin an upstream Chromium Stable tag and fetch it with `depot_tools`. Keep all Orbit code in `src/orbit/` (a separate repository, gclient-managed). Hook in through:

1. **Build-time overrides.** GN args, `BUILDFLAG(IS_ORBIT)`, branding (`chrome/app/theme/orbit`, `BRANDING`), and feature defaults (`base::Feature` overrides). These need no source edits.
2. **Source-shadowing overrides.** A `chromium_src/` include-path shim. Orbit replaces or extends upstream symbols without editing the upstream file. This pattern is proven at scale in other Chromium-derived browsers.
3. **Explicit patches.** `patches/*.patch`, as few as possible, each with a tracking issue and a stated reason.

The Orbit UI (sidebar, Command Bar, Split View, Spaces) is built with **Chromium Views** inside Chromium's `BrowserView`, backed by Orbit **KeyedServices** per Profile. Live tabs stay in Chrome's `TabStripModel`, so every extension API, DevTools, permission UI and session-restore path keeps working.

| | |
|---|---|
| Advantages | Full extension compatibility (it *is* Chrome's tab model). DevTools, profiles, permissions, password manager, autofill, downloads, PDF and Safe Browsing come for free. Orbit takes upstream Stable or security tags directly, with no third-party lag. The tab model can be fully controlled. Chromium's own test infrastructure is available (browser_tests, interactive_ui_tests, pixel tests). |
| Disadvantages | Heavy build: about 100+ GB of disk, and a full build takes about 1–3 h on Apple Silicon (**measure at P-1**). Views is not AppKit, so native feel takes deliberate work: vibrancy, traffic-light placement and menu integration via `NSWindow`/`NativeWidgetMac`. The contributor barrier is high. Patch upkeep runs every 4 weeks (the Chromium major cadence). |
| Security | The best available. All Chromium security UI and process isolation are kept. Orbit code runs in the browser process, so IPC and WebUI rules apply (see SECURITY_MODEL.md). |
| Patch burden | Target **≤ 40 patch files, ≤ 60 upstream files touched** at P0. Hiding the horizontal tab strip and inserting the sidebar into `BrowserView` layout are the main unavoidable patches. |
| macOS integration | Good, with effort. Chrome's Mac frame (`BrowserFrameMac`, `NativeWidgetNSWindowBridge`) already handles traffic lights, full screen and the native menu bar (`chrome/browser/ui/cocoa/main_menu_builder.mm`). |
| Windows | Strong. Views is cross-platform, so Windows later gets the same code with a Windows frame. |

### Option C: Electron (rejected)

Electron's `WebContentsView` would make the UI easy to build. It is rejected for these reasons:

- Extension support is partial: there is no `chrome.tabs` parity and no Web Store install flow.
- No Chrome profile, password-manager, autofill or Safe Browsing UI.
- Upstream security releases arrive with Electron's own lag.
- The shell UI would run in a renderer with Node privileges, a larger attack surface for a browser.

Electron offers no tradeoff that the brief's goals would accept.

## Comparison summary

| Criterion | A: CEF | **B: Chromium-derived** | C: Electron |
|---|---|---|---|
| Initial complexity | Medium | High | Low |
| Long-term complexity | High (reimplementations) | Medium (patch rebase) | High |
| Extension compatibility | Partial | **Full** | Partial |
| DevTools | Yes | **Yes (native)** | Yes |
| Profiles / permissions / password manager | Reimplement | **Native** | Reimplement |
| Security update latency | CEF release lag | **Same day as Stable possible** | Electron lag |
| Patch burden | None | Small to medium, tracked | None |
| UI fidelity achievable | High (AppKit) | High (Views, with effort) | High |
| Windows path | Separate shell | **Shared Views code** | Shared |
| Contributor accessibility | Good | Hard (mitigated by CI-built artifacts) | Good |

## Consequences

- Orbit's repository is the **overlay** (`orbit/`), not a Chromium fork. Upstream is fetched by script at a pinned tag.
- Every upstream modification lives in `patches/` or `chromium_src/` and is counted in CI (UPSTREAM_STRATEGY.md).
- The Orbit data model (Spaces, sidebar items, folders, split groups) is an Orbit KeyedService with its own persistence. It references live tabs through Chromium handles (`tabs::TabHandle` / `SessionID`). This mirrors what Arc's on-disk state shows (§3 of REVERSE_ENGINEERING.md): sidebar items exist apart from live WebContents.
- Contributors need either a full Chromium checkout or CI-published dev builds. The dev builds are a P-1 deliverable.

## Conditions that would reverse this decision (P-1 kill criteria)

1. Hiding the tab strip and adding a sidebar needs more than ~15 patch files, or touches `BrowserView` in ways that conflict on every upgrade (measured over 2 consecutive Chromium majors).
2. Tabs in inactive Spaces cannot be kept in or out of `TabStripModel` without breaking extension `chrome.tabs` semantics.
3. Native macOS quality (traffic lights inset in the sidebar, vibrancy, rounded web-content card) cannot be reached without patching `NativeWidgetMac` heavily.
4. Rebasing to the next Chromium major takes more than 3 engineer-days.

If any of these occurs, re-evaluate **Option A (CEF)** with an AppKit shell, and accept reduced extension compatibility as a documented limitation.
