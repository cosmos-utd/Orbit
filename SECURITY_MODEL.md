# Orbit Security Model

**Orbit is pre-alpha and is not production-secure.** It has had no security review. This document states the assumptions, boundaries and deferred areas.

## 1. Trust boundaries

| Boundary | Rule |
|---|---|
| Renderer ↔ browser | Orbit inherits Chromium's site isolation and sandbox **unchanged**. Orbit adds no Mojo interfaces to web renderers. |
| Orbit WebUI (`chrome://orbit-*`) ↔ browser | Use standard WebUI Mojo with the WebUI-only binder. Every message is validated in the browser process. No WebUI may be reachable from web origins. |
| Orbit UI (Views) | Runs in the browser process and never evaluates web content. |
| Extensions | Chromium's extension permission system, unchanged. Orbit-specific state (Spaces, folders) is **not** exposed to extensions in P0. A future `orbit.*` API needs its own security design. |
| Automation (AppleScript, P2) | Off by default. JavaScript execution through scripting needs explicit user opt-in. Arc exposes `execute` (E-14), which is a powerful surface. |
| Persistence | Workspace DB in the profile directory with the same file permissions as other profile data. It holds URLs and titles, which are sensitive browsing data, so they are cleared with "Clear browsing data" where semantically appropriate. |

## 2. Non-negotiables

- Never disable the sandbox, site isolation, Safe Browsing, certificate verification or HSTS for convenience. CI checks GN args for `is_official_build`-compatible security flags.
- Keep `--no-sandbox` and similar switches out of production launch paths.
- Ship signed, notarised builds with the hardened runtime. Request only the entitlements Chromium itself needs.
- Take upstream security releases within 72 h (UPSTREAM_STRATEGY §1).

## 3. Security-sensitive features: strategy

| Feature | Strategy |
|---|---|
| Password manager, autofill, payments | Use Chromium's implementations unchanged (OS Keychain via `OSCrypt`). No Orbit replacement. |
| Site permissions | Chromium permission prompts and content settings. Orbit UI may *surface* them (e.g. in the address pill), but the decision logic stays upstream. |
| Certificates and interstitials | Upstream, unchanged. |
| Sync and accounts | **Deferred.** Google sync is unavailable to third-party Chromium builds. Any Orbit sync (e.g. of the workspace) needs an end-to-end encryption design and review first. Arc uses CloudKit and Firebase for this (E-05); Orbit will not copy that without a design. |
| Crash reporting and telemetry | Off by default, opt-in only. Choose a self-hostable backend. |
| Updates | Signed update feed (EdDSA), with keys kept offline. |
| Extension install | Chrome Web Store install flow, subject to its terms for third-party browsers. Unpacked loading for developers. |

## 4. Known limitations

- No independent audit.
- Patches to `BrowserView` and frame code are in the browser process. A bug there is a browser-process bug, so patches need review by someone familiar with Chromium UI code.
- Orbit-generated thumbnails and previews (P1 tab previews) must never be captured for incognito windows or shown across profiles.
