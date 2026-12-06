#!/usr/bin/env python3
"""Offline installer regressions. All writable paths and commands are isolated."""
import os
from pathlib import Path
import struct
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
SETUP = ROOT / "install/labtool-setup.sh"


def executable(path, text):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text("#!/bin/sh\n" + text)
    path.chmod(0o755)


class SetupTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory(prefix="free48-setup-test-")
        self.base = Path(self.temp.name)
        self.home = self.base / "home"
        self.home.mkdir()
        self.env = {**os.environ, "HOME": str(self.home), "APT_CHECK": "no",
                    "XDG_CONFIG_HOME": str(self.base / "config"),
                    "XDG_DATA_HOME": str(self.base / "data"),
                    "LT48_DATA_PREFIX": str(self.base / "vendor"),
                    "LT48_PREFIX": str(self.home / "free48"),
                    "LT48_BUILD_DIR": str(self.base / "build")}

    def tearDown(self):
        self.temp.cleanup()

    def run_setup(self, *args, **changes):
        return subprocess.run(["sh", str(SETUP), *args], env={**self.env, **changes},
                              cwd=ROOT, text=True, capture_output=True)

    def test_help_and_missing_argument(self):
        self.assertEqual(self.run_setup("--help").returncode, 0)
        result = self.run_setup("data", "--exe")
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("--exe richiede un percorso", result.stderr)

    def test_clean_rejects_home_and_unrelated_directory(self):
        sentinel = self.home / "keep.txt"
        sentinel.write_text("keep")
        for prefix in (self.home, self.home / ".", self.home / "missing/.."):
            self.assertNotEqual(self.run_setup("--clean-all", LT48_PREFIX=str(prefix)).returncode, 0)
            self.assertTrue(sentinel.is_file())
        unrelated = self.home / "documents"
        unrelated.mkdir()
        self.assertNotEqual(self.run_setup("--clean-all", LT48_PREFIX=str(unrelated)).returncode, 0)
        self.assertTrue(unrelated.is_dir())

    def test_clean_removes_only_application(self):
        prefix = Path(self.env["LT48_PREFIX"])
        executable(prefix / "bin/labtool48", "exit 0\n")
        executable(prefix / "bin/labtool48-gtk", "exit 0\n")
        vendor = Path(self.env["LT48_DATA_PREFIX"])
        vendor.mkdir()
        (vendor / "keep.rez").write_text("test fixture")
        result = self.run_setup("--clean-all")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertFalse(prefix.exists())
        self.assertTrue((vendor / "keep.rez").is_file())

    def test_failed_install_cannot_run_stale_binary(self):
        tools = self.base / "tools"
        executable(tools / "cmake", 'case "$1" in --install) echo "mock failure"; exit 42;; esac\nexit 0\n')
        marker = self.base / "stale-binary-ran"
        executable(Path(self.env["LT48_PREFIX"]) / "bin/labtool48", f'touch "{marker}"\n')
        result = self.run_setup("install", PATH=f"{tools}:{os.environ['PATH']}")
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("rc=42", result.stderr)
        self.assertFalse(marker.exists())


class MediaInspectorTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temp = tempfile.TemporaryDirectory(prefix="free48-media-test-")
        cls.base = Path(cls.temp.name)
        cls.tool = cls.base / "istool"
        subprocess.run(["cc", "-std=c99", "-Wall", "-Wextra", "-Werror", "-O2",
                        str(ROOT / "microshit/istool.c"), "-o", str(cls.tool)], check=True)

    @classmethod
    def tearDownClass(cls):
        cls.temp.cleanup()

    @staticmethod
    def record(offset):
        return struct.pack("<IQQQ", 0x40002, 10, 5, offset) + bytes.fromhex("1234567890abcdef1234567890abcdef")

    def test_adjacent_records_and_range_validation(self):
        media = self.base / "fixture.exe"
        records = self.record(1000) + self.record(1010) + self.record(1999)
        media.write_bytes(records + bytes(2000 - len(records)))
        result = subprocess.run([str(self.tool), "count", str(media)], text=True,
                                capture_output=True, check=True)
        self.assertEqual(result.stdout.strip(), "2")

    def test_record_limit_is_a_controlled_error(self):
        media = self.base / "many.exe"
        count = 4097
        start = count * 44
        media.write_bytes(b"".join(self.record(start + i * 10) for i in range(count)) + bytes(count * 10))
        result = subprocess.run([str(self.tool), "count", str(media)], text=True, capture_output=True)
        self.assertEqual(result.returncode, 2)
        self.assertIn("too many media records", result.stderr)


if __name__ == "__main__":
    unittest.main()
