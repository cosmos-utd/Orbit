# Orbit

**An open-source, productivity-first desktop browser built on Chromium.**

Orbit is organised around workspaces: a vertical sidebar, Spaces, pinned tabs, Favorites, a Command Bar and Split View. Its initial interaction model is an independent reimplementation of workflows studied in Arc Browser. Orbit uses no Arc code, assets or branding, and it will grow its own identity over time.

> **Status: Phase 0 (reverse engineering + architecture).** There is no runnable browser yet. The next milestone is the P-1 technical proof. See [ROADMAP.md](ROADMAP.md).

## Documents

| Doc | Purpose |
|---|---|
| [ARCHITECTURE.md](ARCHITECTURE.md) | System design: overlay on Chromium, workspace model, UI components |
| [docs/adr/ADR-001-browser-foundation.md](docs/adr/ADR-001-browser-foundation.md) | CEF vs Chromium-derived vs Electron decision (**GO for P-1**) |
| [UPSTREAM_STRATEGY.md](UPSTREAM_STRATEGY.md) | Chromium pinning, patch tiers, upgrade process, metrics |
| [SECURITY_MODEL.md](SECURITY_MODEL.md) | Trust boundaries, sensitive-feature strategy, limitations |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | Evidence log for the Arc reference (version 1.174.3) |
| [ARC_FEATURE_MATRIX.md](ARC_FEATURE_MATRIX.md) | Structured feature/behaviour matrix |
| [ROADMAP.md](ROADMAP.md) | Phases, P-1 plan, P0/P1/P2, risks, known unknowns |
| [CONTRIBUTING.md](CONTRIBUTING.md) · [SECURITY.md](SECURITY.md) · [CHANGELOG.md](CHANGELOG.md) | Project process |

## Building

See [docs/BUILDING.md](docs/BUILDING.md). The tooling and workspace-model tests run without a Chromium checkout. A full Orbit build needs full Xcode and about 150 GiB of free disk, and has not been done yet (P-1).

## License

BSD 3-Clause (see [LICENSE](LICENSE)), matching Chromium's licence. Third-party notices: [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

Arc is a trademark of The Browser Company. Orbit is not affiliated with or endorsed by The Browser Company.
