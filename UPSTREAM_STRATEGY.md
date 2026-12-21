# Upstream Chromium Strategy

Keeping Orbit current with Chromium is a first-class architectural metric. Orbit is an **overlay on pinned upstream Chromium, not a fork**.

## 1. Version pinning

- `build/CHROMIUM_VERSION` holds the exact upstream tag (for example `NNN.0.XXXX.YY`). It is chosen at P-1 kickoff from the then-current **Stable** release (chromiumdash.appspot.com). For reference, Arc 1.174.3 ships Chromium 158.0.8127.89 (E-02).
- Orbit follows **Stable**, never Dev or Canary, for releases. A canary CI job builds against the next Beta to see conflicts early.
- Security-only point releases (same major) are taken **within 72 h** of upstream. Major upgrades follow every 4 weeks, within 2 weeks of Stable promotion.

## 2. Modification tiers (from cheapest to most expensive)

| Tier | Mechanism | Counted as patch? | Example |
|---|---|---|---|
| 0 | GN args, `BUILDFLAG`, feature overrides, branding dir | No | Disable horizontal tab-strip features; product name |
| 1 | New files in `orbit/`, registered through existing extension points (KeyedService factories, WebUI configs, ColorMixer, BrowserWindowFeatures) | No | WorkspaceService, Command Bar |
| 2 | `chromium_src/` include shadowing (wraps or extends an upstream file without editing it) | **Yes, as an override** | Add a hook in `BrowserViewLayout` |
| 3 | `patches/NNNN-<area>-<desc>.patch` | **Yes** | Insert the sidebar slot; hide the tab strip |

A Tier 3 change is allowed only when Tiers 0–2 are shown not to work. Every Tier 2/3 entry needs:

- a header comment: reason, owner, tracking issue, upstreamable? (y/n);
- an entry in `patches/INDEX.md`;
- a test that fails if the hook disappears.

## 3. Metrics (published by CI per upgrade)

| Metric | P-1 target | P0 budget |
|---|---|---|
| Patch files | ≤ 10 | ≤ 40 |
| Upstream files modified (patches + overrides) | ≤ 15 | ≤ 60 |
| Patch conflicts per major upgrade | measured | ≤ 5 |
| Engineer-hours per major upgrade | measured | ≤ 24 |
| Build failures caused by upstream API change | measured | tracked |
| Test regressions after upgrade | measured | 0 before release |

If two consecutive upgrades exceed the budget, that triggers an architecture review (ADR-001 kill criteria).

## 4. Upgrade process

1. `tools/upgrade.py --to <tag>`: sync the upstream tag and run hooks.
2. `tools/patches.py apply`: apply in order and stop at the first conflict with a report.
3. Resolve conflicts, then `tools/patches.py refresh` to regenerate the patch files.
4. Build `orbit` and the tests. Run unit, browser and interactive-UI tests plus pixel tests.
5. Update `CHROMIUM_VERSION` and `CHANGELOG.md` (including upstream security-fix CVE links), and record the metrics.
6. Release through Sparkle-compatible signed updates (format and signing chosen at P0).

## 5. Reducing divergence over time

- Prefer upstream extension points. When one is missing, propose it upstream (a generic hook in `BrowserViewLayout`, for example) instead of carrying a patch forever.
- Track upstream Chromium vertical-tabs and split-view work (**status unknown; check at P-1**). If it lands, Orbit should build on it rather than duplicate it.
- Do not modify content/, Blink, V8, the sandbox, net/ or crypto code for product reasons.
