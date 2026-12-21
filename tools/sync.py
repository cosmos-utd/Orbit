#!/usr/bin/env python3
# Copyright 2026 The Orbit Authors
# SPDX-License-Identifier: BSD-3-Clause
"""Fetch the pinned Chromium release and attach the Orbit overlay.

Layout produced under --work-dir (default ~/orbit-src):

  <work-dir>/.gclient
  <work-dir>/src/            upstream Chromium at refs/tags/<CHROMIUM_VERSION>
  <work-dir>/src/orbit  ->   this repository (symlink)

Steps: write .gclient, `gclient sync` (shallow, no history), run hooks, link
the overlay, apply patches. Use --dry-run to print the plan without running it.
The fetch downloads tens of GiB; run tools/check_env.py first.
"""

import argparse
import os
import shlex
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CHROMIUM_URL = "https://chromium.googlesource.com/chromium/src.git"
DEPOT_TOOLS_URL = "https://chromium.googlesource.com/chromium/tools/depot_tools.git"


def read_version(root=ROOT):
    with open(os.path.join(root, "build", "CHROMIUM_VERSION")) as fh:
        v = fh.read().strip()
    parts = v.split(".")
    if len(parts) != 4 or not all(p.isdigit() for p in parts):
        raise ValueError(f"build/CHROMIUM_VERSION is not a Chromium version: {v!r}")
    return v


def gclient_config(version):
    return (
        "solutions = [\n"
        "  {\n"
        '    "name": "src",\n'
        f'    "url": "{CHROMIUM_URL}@refs/tags/{version}",\n'
        '    "managed": False,\n'
        '    "custom_deps": {},\n'
        '    "custom_vars": {"checkout_pgo_profiles": True},\n'
        "  },\n"
        "]\n"
        'target_os = ["mac"]\n'
    )


def plan(work_dir, version, depot_tools):
    """Return the ordered list of (description, argv | callable-name) steps."""
    src = os.path.join(work_dir, "src")
    gclient = os.path.join(depot_tools, "gclient")
    steps = []
    if not os.path.isdir(depot_tools):
        steps.append(("clone depot_tools", ["git", "clone", "--depth=1", DEPOT_TOOLS_URL, depot_tools]))
    steps += [
        ("write .gclient", "write_gclient"),
        ("sync Chromium " + version,
         [gclient, "sync", "--no-history", "--nohooks", "--shallow",
          "--revision", f"src@refs/tags/{version}"]),
        ("run hooks", [gclient, "runhooks"]),
        ("link overlay", "link_overlay"),
        ("apply patches", [sys.executable, os.path.join(ROOT, "tools", "patches.py"), "apply", src]),
    ]
    return steps


def link_overlay(src, root=ROOT):
    link = os.path.join(src, "orbit")
    if os.path.islink(link):
        if os.path.realpath(link) == os.path.realpath(root):
            return
        raise RuntimeError(f"{link} points elsewhere: {os.readlink(link)}")
    if os.path.exists(link):
        raise RuntimeError(f"{link} exists and is not a symlink")
    os.symlink(root, link)


def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--work-dir", default=os.path.expanduser("~/orbit-src"))
    p.add_argument("--depot-tools", default=os.path.expanduser("~/depot_tools"))
    p.add_argument("--dry-run", action="store_true")
    args = p.parse_args(argv)

    version = read_version()
    work_dir = os.path.abspath(args.work_dir)
    steps = plan(work_dir, version, args.depot_tools)
    env = dict(os.environ, PATH=args.depot_tools + os.pathsep + os.environ.get("PATH", ""))

    for desc, action in steps:
        shown = action if isinstance(action, str) else shlex.join(action)
        print(f"==> {desc}: {shown}")
        if args.dry_run:
            continue
        if action == "write_gclient":
            os.makedirs(work_dir, exist_ok=True)
            with open(os.path.join(work_dir, ".gclient"), "w") as fh:
                fh.write(gclient_config(version))
        elif action == "link_overlay":
            link_overlay(os.path.join(work_dir, "src"))
        else:
            subprocess.run(action, cwd=work_dir if os.path.isdir(work_dir) else None, env=env, check=True)
    return 0


if __name__ == "__main__":
    sys.exit(main())
