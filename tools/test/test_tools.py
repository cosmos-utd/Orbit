# Copyright 2026 The Orbit Authors
# SPDX-License-Identifier: BSD-3-Clause
"""Tests for tools/patches.py, tools/sync.py and tools/check_env.py.

Run: python3 -m unittest discover -s tools/test
"""

import os
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

import check_env  # noqa: E402
import patches  # noqa: E402
import sync  # noqa: E402


def git(cwd, *args):
    subprocess.run(["git", "-C", cwd, *args], check=True, capture_output=True)


def make_repo(path, files):
    os.makedirs(path)
    git(path, "init", "-q")
    git(path, "config", "user.email", "t@example.com")
    git(path, "config", "user.name", "t")
    for rel, content in files.items():
        full = os.path.join(path, rel)
        os.makedirs(os.path.dirname(full), exist_ok=True)
        with open(full, "w") as fh:
            fh.write(content)
    git(path, "add", "-A")
    git(path, "commit", "-qm", "base")


UPSTREAM = {
    "chrome/browser/ui/browser_view.cc": "line1\nline2\nline3\n",
    "BUILD.gn": "group(\"root\") {\n  deps = []\n}\n",
}


class PatchesTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.src = os.path.join(self.tmp.name, "src")
        self.pdir = os.path.join(self.tmp.name, "patches")
        self.odir = os.path.join(self.tmp.name, "chromium_src")
        make_repo(self.src, UPSTREAM)

    def tearDown(self):
        self.tmp.cleanup()

    def edit(self, rel, content):
        with open(os.path.join(self.src, rel), "w") as fh:
            fh.write(content)

    def test_patch_name(self):
        self.assertEqual(patches.patch_name("a/b/c.cc"), "a-b-c.cc.patch")

    def test_refresh_ignores_overlay_and_round_trips(self):
        self.edit("chrome/browser/ui/browser_view.cc", "line1\nORBIT\nline3\n")
        os.makedirs(os.path.join(self.src, "orbit"))
        self.edit("orbit/x.cc", "own code\n")
        git(self.src, "add", "orbit/x.cc")  # tracked, but Orbit-owned

        written, removed = patches.refresh(self.src, self.pdir)
        self.assertEqual(written, ["chrome-browser-ui-browser_view.cc.patch"])
        self.assertEqual(removed, [])

        # Re-running with no change writes nothing.
        self.assertEqual(patches.refresh(self.src, self.pdir), ([], []))

        # Reset the checkout and re-apply.
        git(self.src, "reset", "-q", "--hard")
        git(self.src, "clean", "-qfd")
        applied, failed, _ = patches.apply(self.src, self.pdir)
        self.assertIsNone(failed)
        self.assertEqual(len(applied), 1)
        with open(os.path.join(self.src, "chrome/browser/ui/browser_view.cc")) as fh:
            self.assertIn("ORBIT", fh.read())

    def test_refresh_removes_stale_patch(self):
        self.edit("BUILD.gn", "changed\n")
        patches.refresh(self.src, self.pdir)
        git(self.src, "checkout", "--", "BUILD.gn")
        _, removed = patches.refresh(self.src, self.pdir)
        self.assertEqual(removed, ["BUILD.gn.patch"])

    def test_apply_reports_conflict(self):
        self.edit("chrome/browser/ui/browser_view.cc", "line1\nORBIT\nline3\n")
        patches.refresh(self.src, self.pdir)
        git(self.src, "checkout", "--", ".")
        # Upstream moves on and rewrites the same line.
        self.edit("chrome/browser/ui/browser_view.cc", "line1\nUPSTREAM\nline3\n")
        git(self.src, "commit", "-qam", "upstream change")
        applied, failed, msg = patches.apply(self.src, self.pdir)
        self.assertEqual(applied, [])
        self.assertEqual(failed, "chrome-browser-ui-browser_view.cc.patch")
        self.assertTrue(msg)

    def test_stats_and_verify(self):
        self.edit("BUILD.gn", "group(\"root\") {\n  deps = [ \"//orbit\" ]\n}\n")
        patches.refresh(self.src, self.pdir)
        os.makedirs(os.path.join(self.odir, "chrome/browser"))
        open(os.path.join(self.odir, "chrome/browser/foo.cc"), "w").close()

        s = patches.stats(self.pdir, self.odir)
        self.assertEqual(s["patch_files"], 1)
        self.assertEqual(s["override_files"], 1)
        self.assertEqual(s["upstream_files_modified"], 2)
        self.assertEqual((s["patch_lines_added"], s["patch_lines_removed"]), (1, 1))

        index = os.path.join(self.pdir, "INDEX.md")
        with open(index, "w") as fh:
            fh.write("| Name | Why |\n|---|---|\n| `BUILD.gn.patch` | root dep |\n")
        self.assertEqual(patches.verify(self.pdir, self.odir, index),
                         ["chromium_src/chrome/browser/foo.cc"])

    def test_repo_index_is_consistent(self):
        # The real repository must always pass verification.
        self.assertEqual(patches.verify(), [])


class SyncTest(unittest.TestCase):
    def test_read_version(self):
        v = sync.read_version()
        self.assertEqual(len(v.split(".")), 4)

    def test_read_version_rejects_garbage(self):
        with tempfile.TemporaryDirectory() as d:
            os.makedirs(os.path.join(d, "build"))
            with open(os.path.join(d, "build", "CHROMIUM_VERSION"), "w") as fh:
                fh.write("main\n")
            with self.assertRaises(ValueError):
                sync.read_version(d)

    def test_gclient_config_is_valid_python_and_pins_tag(self):
        ns = {}
        exec(sync.gclient_config("159.0.8154.113"), ns)
        self.assertEqual(ns["solutions"][0]["url"], sync.CHROMIUM_URL + "@refs/tags/159.0.8154.113")
        self.assertEqual(ns["target_os"], ["mac"])

    def test_plan_clones_depot_tools_only_when_missing(self):
        with tempfile.TemporaryDirectory() as d:
            missing = sync.plan(d, "1.2.3.4", os.path.join(d, "nope"))
            present = sync.plan(d, "1.2.3.4", d)
        self.assertEqual(missing[0][0], "clone depot_tools")
        self.assertNotEqual(present[0][0], "clone depot_tools")
        self.assertEqual(present[-1][0], "apply patches")

    def test_link_overlay(self):
        with tempfile.TemporaryDirectory() as d:
            src = os.path.join(d, "src")
            os.makedirs(src)
            sync.link_overlay(src, root=d)
            sync.link_overlay(src, root=d)  # idempotent
            self.assertEqual(os.path.realpath(os.path.join(src, "orbit")), os.path.realpath(d))
            with self.assertRaises(RuntimeError):
                sync.link_overlay(src, root=src)


class CheckEnvTest(unittest.TestCase):
    def test_ram_thresholds(self):
        g = check_env.GIB
        self.assertEqual(check_env.check_ram(8 * g).status, "FAIL")
        self.assertEqual(check_env.check_ram(16 * g).status, "WARN")
        self.assertEqual(check_env.check_ram(64 * g).status, "PASS")

    def test_disk_walks_up_to_existing_dir(self):
        c = check_env.check_disk("/definitely/not/here/orbit-src", min_gib=0)
        self.assertEqual(c.status, "PASS")
        self.assertIn("at /", c.detail)

    def test_python(self):
        self.assertEqual(check_env.check_python((3, 8)).status, "FAIL")
        self.assertEqual(check_env.check_python((3, 12)).status, "PASS")


if __name__ == "__main__":
    unittest.main()
