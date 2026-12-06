#!/usr/bin/env python3
"""Offline installer regressions. All writable paths and commands are isolated."""
import os
from pathlib import Path
import hashlib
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
                        str(ROOT / "microshit/istool.c"), "-o", str(cls.tool), "-lz"], check=True)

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




class ExtractorTests(unittest.TestCase):
    """Synthetic ISc( cabinet: validates the extractor beyond the real installer."""

    @staticmethod
    def build_cab(path):
        import zlib
        def u16(text):
            return b"".join(struct.pack("<H", ord(c)) for c in text) + b"\x00\x00"
        # libunshield obfuscated entry: the extractor applies the transform
        # to the stored stream to obtain the file bytes below.
        raw = b"stored-payload\x00more"
        seed = 0
        decoded = bytearray()
        for byte in raw:
            v = (byte ^ 0xD5) & 0xFF
            v = ((v >> 2) | (v << 6)) & 0xFF
            v = (v - (seed % 0x47)) & 0xFF
            seed += 1
            decoded.append(v)
        plain = bytes(decoded)
        chunk = zlib.compressobj(6, zlib.DEFLATED, -15)
        packed = chunk.compress(b"compressed-payload-bytes") + chunk.flush()
        c1_md5 = hashlib.md5(b"compressed-payload-bytes").digest()
        c2_md5 = hashlib.md5(plain).digest()  # extracted bytes, not the stream
        # volume 0: header. Volume 1: data blobs.
        header = bytearray(struct.pack("<5I", 0x28635349, 0x04000898, 0, 0x200, 0x40))
        header += bytes(64)                       # volume header area
        cab = bytearray(0x240)
        fto = 0x60
        struct.pack_into("<I", cab, 0x0C, fto)
        struct.pack_into("<I", cab, 0x14, 0x1C0)  # table size
        struct.pack_into("<I", cab, 0x18, 0x1C0)
        struct.pack_into("<I", cab, 0x1C, 1)      # dirs
        struct.pack_into("<I", cab, 0x28, 2)      # files
        struct.pack_into("<I", cab, 0x2C, 8)      # descriptor array offset
        # Table layout (as in 14.40): [dir name offsets u32...] then the
        # descriptor array at fto2, then the UTF-16 name pool. File names live
        # inside each descriptor, not in the table head.
        table = bytearray()
        table += struct.pack("<I", 0x04)                    # dir0 name offset
        table += u16("d") + b"\x00\x00"                     # dir names pool
        table += u16("c1.bin") + b"\x00\x00"
        table += u16("c2.bin") + b"\x00\x00"
        fto2 = len(table)                                   # descriptor array
        f0_name_off = 0x04 + len(u16("d")) + 2
        f1_name_off = f0_name_off + len(u16("c1.bin")) + 2
        struct.pack_into("<I", cab, 0x2C, fto2)
        body = table + bytes(0x1C0 - len(table))
        cab[fto:fto + len(body)] = body
        # descriptors
        data_off1 = 0x200  # inside data volume, after its own 0x200 header
        payload1 = struct.pack("<H", len(packed)) + packed
        data_off2 = 0x200 + len(payload1)
        fd0 = struct.pack("<HQQ", 0x0004, len(b"compressed-payload-bytes"), len(payload1))
        fd0 += struct.pack("<Q", data_off1) + c1_md5
        fd0 += bytes(0x3A - len(fd0))
        fd0 += struct.pack("<IH", f0_name_off, 0)
        fd0 += bytes(0x55 - len(fd0))
        fd0 += struct.pack("<H", 1)
        fd1 = struct.pack("<HQQ", 0x0002, len(plain), len(plain))
        fd1 += struct.pack("<Q", data_off2) + c2_md5
        fd1 += bytes(0x3A - len(fd1))
        fd1 += struct.pack("<IH", f1_name_off, 0)
        fd1 += bytes(0x55 - len(fd1))
        fd1 += struct.pack("<H", 1)
        cab[fto + fto2:fto + fto2 + len(fd0)] = fd0
        cab[fto + fto2 + 0x57:fto + fto2 + 0x57 + len(fd1)] = fd1
        struct.pack_into("<I", header, 0x10, len(cab))  # descriptor size
        header += bytes(0x200 - len(header))
        header += cab
        vol1 = struct.pack("<5I", 0x28635349, 0x04000898, 0, 0x200, 0)
        vol1 += bytes(64) + bytes(0x200 - 84)
        vol1 += payload1 + raw
        path.write_bytes(bytes(header) + vol1)
        return {"c1.bin": b"compressed-payload-bytes", "c2.bin": plain}

    @classmethod
    def setUpClass(cls):
        cls.temp = tempfile.TemporaryDirectory(prefix="free48-extract-test-")
        cls.base = Path(cls.temp.name)
        cls.tool = cls.base / "istool"
        subprocess.run(["cc", "-std=c99", "-Wall", "-Wextra", "-Werror", "-O2",
                        str(ROOT / "microshit/istool.c"), "-o", str(cls.tool), "-lz"], check=True)

    @classmethod
    def tearDownClass(cls):
        cls.temp.cleanup()

    def test_extract_roundtrip(self):
        import hashlib
        cab = self.base / "mini.exe"
        expected = self.build_cab(cab)
        out = self.base / "out"
        result = subprocess.run([str(self.tool), "extract", str(cab), str(out)],
                                capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("EXTRACTED 2", result.stdout)
        for name, content in expected.items():
            self.assertEqual((out / name).read_bytes(), content)

    def test_extract_rejects_corrupt_payload(self):
        cab = self.base / "broken.exe"
        self.build_cab(cab)
        data = bytearray(cab.read_bytes())
        data[-3] ^= 0xFF                      # damage the stored payload
        cab.write_bytes(bytes(data))
        out = self.base / "out-broken"
        result = subprocess.run([str(self.tool), "extract", str(cab), str(out)],
                                capture_output=True, text=True)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("md5 mismatch", result.stderr)

if __name__ == "__main__":
    unittest.main()
