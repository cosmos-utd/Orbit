#!/usr/bin/env python3
# Copyright 2026 The Orbit Authors
# SPDX-License-Identifier: BSD-3-Clause
"""Manage Orbit's patches against upstream Chromium.

Layout: one patch file per modified upstream file, named after its path with
'/' replaced by '-' (e.g. chrome-browser-ui-views-frame-browser_view.cc.patch).
One-file-per-patch keeps conflicts local and makes "upstream files modified"
equal to the number of patch files (UPSTREAM_STRATEGY.md section 3).

Commands:
  apply   <src>  apply every patch to a clean Chromium checkout; stop at the first conflict
  refresh <src>  regenerate patches from the checkout's modified upstream files
  stats          print patch / override metrics (JSON)
  verify         check every patch and chromium_src override is listed in patches/INDEX.md
"""

import argparse
import json
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PATCH_DIR = os.path.join(ROOT, "patches")
OVERRIDE_DIR = os.path.join(ROOT, "chromium_src")
INDEX = os.path.join(PATCH_DIR, "INDEX.md")
# Paths inside the Chromium checkout that belong to Orbit, never patched.
OWN_PATHS = ("orbit/",)


def patch_name(upstream_path):
    return upstream_path.replace("/", "-") + ".patch"


def _git(src, *args, check=True):
    return subprocess.run(["git", "-C", src, *args], capture_output=True, text=True, check=check)


def list_patches(patch_dir=PATCH_DIR):
    if not os.path.isdir(patch_dir):
        return []
    return sorted(f for f in os.listdir(patch_dir) if f.endswith(".patch"))


def list_overrides(override_dir=OVERRIDE_DIR):
    out = []
    for dirpath, _, files in os.walk(override_dir):
        for f in files:
            if f.endswith((".cc", ".h", ".mm", ".gn", ".gni")):
                out.append(os.path.relpath(os.path.join(dirpath, f), override_dir))
    return sorted(out)


def apply(src, patch_dir=PATCH_DIR):
    """Apply all patches. Returns (applied, failed_name_or_None, message)."""
    applied = []
    for name in list_patches(patch_dir):
        path = os.path.join(patch_dir, name)
        r = _git(src, "apply", "--3way", "--whitespace=nowarn", path, check=False)
        if r.returncode != 0:
            return applied, name, (r.stderr or r.stdout).strip()
        applied.append(name)
    return applied, None, ""


def modified_upstream_files(src):
    r = _git(src, "diff", "--name-only", "HEAD")
    files = [f for f in r.stdout.splitlines() if f and not f.startswith(OWN_PATHS)]
    return sorted(files)


def refresh(src, patch_dir=PATCH_DIR):
    """Rewrite patch files from the checkout. Returns (written, removed)."""
    os.makedirs(patch_dir, exist_ok=True)
    wanted = {}
    for f in modified_upstream_files(src):
        diff = _git(src, "diff", "--full-index", "HEAD", "--", f).stdout
        wanted[patch_name(f)] = diff
    written = []
    for name, diff in wanted.items():
        path = os.path.join(patch_dir, name)
        old = open(path).read() if os.path.exists(path) else None
        if old != diff:
            with open(path, "w") as fh:
                fh.write(diff)
            written.append(name)
    removed = []
    for name in list_patches(patch_dir):
        if name not in wanted:
            os.remove(os.path.join(patch_dir, name))
            removed.append(name)
    return written, removed


def stats(patch_dir=PATCH_DIR, override_dir=OVERRIDE_DIR):
    added = removed = 0
    for name in list_patches(patch_dir):
        for line in open(os.path.join(patch_dir, name)):
            if line.startswith("+") and not line.startswith("+++"):
                added += 1
            elif line.startswith("-") and not line.startswith("---"):
                removed += 1
    patches = list_patches(patch_dir)
    overrides = list_overrides(override_dir)
    return {
        "patch_files": len(patches),
        "override_files": len(overrides),
        "upstream_files_modified": len(patches) + len(overrides),
        "patch_lines_added": added,
        "patch_lines_removed": removed,
    }


def indexed_entries(index=INDEX):
    """Names listed in INDEX.md as the first backticked cell of a table row."""
    if not os.path.exists(index):
        return set()
    names = set()
    for line in open(index):
        m = re.match(r"\|\s*`([^`]+)`", line)
        if m:
            names.add(m.group(1))
    return names


def verify(patch_dir=PATCH_DIR, override_dir=OVERRIDE_DIR, index=INDEX):
    listed = indexed_entries(index)
    missing = [p for p in list_patches(patch_dir) if p not in listed]
    missing += ["chromium_src/" + o for o in list_overrides(override_dir)
                if "chromium_src/" + o not in listed]
    return missing


def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = p.add_subparsers(dest="cmd", required=True)
    for c in ("apply", "refresh"):
        sp = sub.add_parser(c)
        sp.add_argument("src", help="path to Chromium src/")
    sub.add_parser("stats")
    sub.add_parser("verify")
    args = p.parse_args(argv)

    if args.cmd == "apply":
        applied, failed, msg = apply(args.src)
        print(f"applied {len(applied)} patch(es)")
        if failed:
            print(f"CONFLICT in {failed}:\n{msg}", file=sys.stderr)
            return 1
    elif args.cmd == "refresh":
        written, removed = refresh(args.src)
        print(f"updated {len(written)}, removed {len(removed)}")
        for n in written:
            print("  M", n)
        for n in removed:
            print("  D", n)
    elif args.cmd == "stats":
        print(json.dumps(stats(), indent=2))
    elif args.cmd == "verify":
        missing = verify()
        if missing:
            print("not listed in patches/INDEX.md:", *missing, sep="\n  ", file=sys.stderr)
            return 1
        print("all patches and overrides are indexed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
