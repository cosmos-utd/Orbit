# Building Orbit

> **Status:** the overlay tooling and the workspace model are ready. **No one has built Orbit inside Chromium yet.** That is P-1 step 2. Commands below the "Full build" heading are the intended flow and are not yet verified.

## 1. Without a Chromium checkout (anyone, minutes)

Runs the tooling tests and the Chromium-independent workspace model tests:

```bash
python3 -m unittest discover -s tools/test
```

```bash
tools/test_model.sh
```

The model test needs only a C++20 compiler (Apple clang 16+ or clang 15+ on Linux).

## 2. Check your machine

```bash
python3 tools/check_env.py
```

| Requirement | Minimum | Why |
|---|---|---|
| macOS on Apple Silicon | — | Initial platform (x86_64 works for Chromium but is untested for Orbit) |
| **Full Xcode** + macOS SDK | the SDK listed in Chromium's `docs/mac_build_instructions.md` for the pinned version | Command Line Tools alone cannot build Chromium |
| Free disk | **150 GiB** | Shallow checkout (~40 GiB) + `out/Release` + headroom (measure in P-1) |
| RAM | 16 GiB (32+ recommended) | Linking `Chromium Framework` is memory-heavy; use `autoninja -j N` with a low N on 16 GiB |
| Python 3.9+, git | — | depot_tools and Orbit tools |

## 3. Full build (unverified)

```bash
python3 tools/sync.py --dry-run
```

```bash
python3 tools/sync.py
```

```bash
cd ~/orbit-src/src && gn gen out/Release --args='import("//orbit/build/args/release.gn")'
```

```bash
cd ~/orbit-src/src && autoninja -C out/Release chrome orbit_unittests
```

Pinned upstream: `build/CHROMIUM_VERSION` (currently Chromium Stable **159.0.8154.113**, picked 2026-12-21 from chromiumdash).

Expected first-build time on an M-series laptop: several hours. P-1 records the real figure.

## 4. Working on patches

```bash
python3 tools/patches.py refresh ~/orbit-src/src
```

```bash
python3 tools/patches.py verify
```

Read UPSTREAM_STRATEGY.md before adding a patch. Every patch needs a row in `patches/INDEX.md`.
