# Contributing to Orbit

Orbit is in Phase 0 (design). The best contributions right now are:

- **Evidence**: Arc behaviour observations added to `ARC_FEATURE_MATRIX.md` with version, method and confidence. Pass 2b items are listed in REVERSE_ENGINEERING §6.
- **Architecture review**: comments on ADR-001 and UPSTREAM_STRATEGY.

## Ground rules

1. **Clean-room.** Do not contribute Arc source, decompiled code, extracted assets, icons or private APIs. Record only externally observable behaviour.
2. **Evidence over memory.** Every behavioural claim names its Arc version and how it was observed, and is marked Confirmed, Probable or Uncertain.
3. **Privacy.** Do not commit screenshots or state dumps that contain personal browsing data. Commit derived measurements or sanitised captures only.
4. **Upstream discipline.** Any change to Chromium files must follow the patch tiers in UPSTREAM_STRATEGY.md and be listed in `patches/INDEX.md`.
5. Small commits, clear messages, tests with code, and docs updated in the same PR.

## Development setup

This is added with P-1 (`tools/sync.py`, build docs).
