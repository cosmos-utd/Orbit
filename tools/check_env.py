#!/usr/bin/env python3
# Copyright 2026 The Orbit Authors
# SPDX-License-Identifier: BSD-3-Clause
"""Check whether this machine can fetch and build Orbit (Chromium + overlay).

Prints one line per requirement (PASS / WARN / FAIL) and exits non-zero if any
requirement fails. Thresholds are deliberately conservative; see
docs/BUILDING.md.
"""

import argparse
import json
import os
import platform
import shutil
import subprocess
import sys
from dataclasses import dataclass, asdict

GIB = 1024**3
MIN_FREE_DISK_GIB = 150   # checkout (~40 GiB, no history) + out/Release + headroom
MIN_RAM_GIB = 16
RECOMMENDED_RAM_GIB = 32
MIN_PYTHON = (3, 9)


@dataclass
class Check:
    name: str
    status: str  # PASS | WARN | FAIL
    detail: str


def _run(cmd):
    try:
        out = subprocess.run(cmd, capture_output=True, text=True, timeout=30)
        return out.returncode, (out.stdout + out.stderr).strip()
    except (OSError, subprocess.TimeoutExpired) as e:
        return 1, str(e)


def check_os():
    if sys.platform != "darwin":
        return Check("os", "FAIL", f"{sys.platform}: macOS is the only supported platform for now")
    return Check("os", "PASS", f"macOS {platform.mac_ver()[0]} ({platform.machine()})")


def check_disk(path, min_gib=MIN_FREE_DISK_GIB):
    probe = path
    while not os.path.exists(probe):
        probe = os.path.dirname(probe) or "/"
    free = shutil.disk_usage(probe).free / GIB
    status = "PASS" if free >= min_gib else "FAIL"
    return Check("disk", status, f"{free:.0f} GiB free at {probe} (need >= {min_gib})")


def check_ram(ram_bytes=None):
    if ram_bytes is None:
        code, out = _run(["sysctl", "-n", "hw.memsize"])
        ram_bytes = int(out) if code == 0 and out.isdigit() else 0
    gib = ram_bytes / GIB
    if gib < MIN_RAM_GIB:
        return Check("ram", "FAIL", f"{gib:.0f} GiB (need >= {MIN_RAM_GIB})")
    if gib < RECOMMENDED_RAM_GIB:
        return Check("ram", "WARN", f"{gib:.0f} GiB (works; >= {RECOMMENDED_RAM_GIB} recommended, use fewer jobs)")
    return Check("ram", "PASS", f"{gib:.0f} GiB")


def check_xcode():
    code, out = _run(["xcodebuild", "-version"])
    if code != 0:
        return Check("xcode", "FAIL",
                     "full Xcode not found (Command Line Tools are not enough); install Xcode and "
                     "run `sudo xcode-select -s /Applications/Xcode.app`")
    return Check("xcode", "PASS", out.splitlines()[0])


def check_python(version=None):
    version = version or sys.version_info[:2]
    ok = tuple(version) >= MIN_PYTHON
    return Check("python", "PASS" if ok else "FAIL", "%d.%d" % tuple(version))


def check_depot_tools():
    if shutil.which("gclient") and shutil.which("autoninja"):
        return Check("depot_tools", "PASS", os.path.dirname(shutil.which("gclient")))
    return Check("depot_tools", "WARN", "not on PATH; tools/sync.py can bootstrap it (see docs/BUILDING.md)")


def check_git():
    return Check("git", "PASS" if shutil.which("git") else "FAIL", shutil.which("git") or "missing")


def run_all(work_dir):
    return [check_os(), check_disk(work_dir), check_ram(), check_xcode(),
            check_python(), check_git(), check_depot_tools()]


def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--work-dir", default=os.path.expanduser("~/orbit-src"),
                   help="where the Chromium checkout will live")
    p.add_argument("--json", action="store_true")
    args = p.parse_args(argv)
    checks = run_all(args.work_dir)
    if args.json:
        print(json.dumps([asdict(c) for c in checks], indent=2))
    else:
        for c in checks:
            print(f"{c.status:4}  {c.name:12} {c.detail}")
    return 1 if any(c.status == "FAIL" for c in checks) else 0


if __name__ == "__main__":
    sys.exit(main())
