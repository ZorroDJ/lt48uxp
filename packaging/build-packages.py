#!/usr/bin/env python3
"""Build project-only Free48 .deb and portable archives without installing them."""

import gzip
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import tarfile
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
PACKAGE = "free48"
HOMEPAGE = "https://github.com/ZorroDJ/lt48uxp"
VERSION = re.search(
    r"project\(labtool48uxp VERSION ([0-9.]+)",
    (ROOT / "CMakeLists.txt").read_text(),
).group(1)


def run(*args, **kwargs):
    return subprocess.run([str(arg) for arg in args], check=True, **kwargs)


def capture(*args, **kwargs):
    return subprocess.check_output([str(arg) for arg in args], text=True, **kwargs)


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def check_install_surface(stage):
    """Allow authored install inputs only, including the three branding assets."""
    prefixes = (
        "usr/bin/", "usr/lib/", "usr/include/labtool48/",
        "usr/share/applications/", "usr/share/labtool48/NewDeviceLib/",
        "usr/share/labtool48/identity/", "usr/share/doc/free48/",
    )
    artwork = {
        "usr/share/icons/hicolor/scalable/apps/labtool48-uxp.svg",
        "usr/share/labtool48/Free48.png",
        "usr/share/labtool48/Laboratorio di Ashurbanipal.png",
    }
    authored_binaries = {
        "usr/share/labtool48/NewDeviceLib/applets/atmel-word-timeout-tail.bin",
        "usr/share/labtool48/identity/identity48_applet.bin",
    }
    forbidden_suffixes = {
        ".rez", ".exe", ".hex", ".dll", ".sys", ".cab", ".bit",
        ".mcs", ".jed", ".svf", ".xsvf", ".rom", ".pcap", ".pcapng",
    }
    for path in stage.rglob("*"):
        relative = path.relative_to(stage).as_posix()
        if path.name.endswith("~") or "custom/local" in relative:
            raise RuntimeError(f"Local-only file in package: {relative}")
        if path.is_symlink():
            if Path(os.readlink(path)).is_absolute() or not path.resolve().is_relative_to(stage):
                raise RuntimeError(f"Non-relocatable package symlink: {relative}")
            continue
        if not path.is_file():
            continue
        if not (relative.startswith(prefixes) or relative in artwork):
            raise RuntimeError(f"Unexpected installed file: {relative}")
        if path.suffix.lower() in forbidden_suffixes:
            raise RuntimeError(f"External resource in package: {relative}")
        if path.suffix.lower() == ".bin" and relative not in authored_binaries:
            raise RuntimeError(f"Unaudited binary in package: {relative}")


def main():
    build = Path(os.environ.get("LT48_BUILD_DIR", ROOT / "build-package")).resolve()
    out = Path(os.environ.get("LT48_DIST_DIR", ROOT / "dist")).resolve()
    out.mkdir(parents=True, exist_ok=True)
    arch = capture("dpkg", "--print-architecture").strip()
    host = {}
    for line in Path("/etc/os-release").read_text().splitlines():
        if "=" in line:
            key, value = line.split("=", 1)
            host[key] = value.strip('"')
    target = f"{host['ID']}{host['VERSION_ID']}-{arch}"
    epoch = int(os.environ.get("SOURCE_DATE_EPOCH", "0"))

    run(sys.executable, ROOT / "packaging/check-source.py", "--root", ROOT)
    run("cmake", "-S", ROOT, "-B", build, "-DCMAKE_BUILD_TYPE=Release",
        "-DCMAKE_INSTALL_PREFIX=/usr", "-DCMAKE_INSTALL_LIBDIR=lib",
        "-DORIGINAL_IDENTITY_APPLET=OFF", "-DBUILD_TESTING=ON")
    run("cmake", "--build", build, "--parallel", os.environ.get("LT48_BUILD_JOBS", "2"))
    run("ctest", "--test-dir", build, "--output-on-failure")

    with tempfile.TemporaryDirectory(prefix="free48-pack-") as temp_name:
        temp = Path(temp_name)
        stage = temp / "stage"
        run("cmake", "--install", build, "--strip", "--component", "Unspecified",
            env={**os.environ, "DESTDIR": str(stage)})
        usr = stage / "usr"
        actual = json.loads(capture(usr / "bin/labtool48", "version", "--json"))
        if actual["version"] != VERSION:
            raise RuntimeError(f"Installed version differs from CMake: {actual}")
        run(usr / "bin/labtool48", "new-device-lib", "validate",
            usr / "share/labtool48/NewDeviceLib", "--json")

        # The embedded liblabtool48 ships in this package. Ask dpkg-shlibdeps
        # to derive only the external ELF dependencies from this host's ABI.
        (temp / "debian").mkdir()
        (temp / "debian/control").write_text(
            "Source: free48\n\nPackage: free48\nArchitecture: any\n"
            "Description: Free48 programmer application\n")
        dependency_output = capture(
            "dpkg-shlibdeps", "-O", "--ignore-missing-info", f"-l{usr / 'lib'}",
            f"-e{usr / 'bin/labtool48'}", f"-e{usr / 'bin/labtool48-gtk'}",
            f"-e{usr / f'lib/liblabtool48.so.{VERSION}'}", cwd=temp)
        depends = next(line.split("=", 1)[1] for line in dependency_output.splitlines()
                       if line.startswith("shlibs:Depends="))
        build_info = {
            "project": "Free48", "version": VERSION, "architecture": arch,
            "build_distribution": host["PRETTY_NAME"], "depends": depends,
            "gtk_version": capture("pkg-config", "--modversion", "gtk4").strip(),
            "upstream": "https://github.com/ashurbanipal-labs/lt48uxp",
            "homepage": HOMEPAGE, "vendor_inputs_included": False,
            "local_research_included": False, "hardware_operations": False,
        }
        doc = usr / "share/doc/free48"
        doc.mkdir(parents=True)
        for name in ("README.md", "VERSION_HISTORY.md"):
            shutil.copy2(ROOT / name, doc / name)
        (doc / "BUILD-INFO.json").write_text(json.dumps(build_info, indent=2) + "\n")
        check_install_surface(stage)

        control = stage / "DEBIAN"
        control.mkdir()
        installed_size = sum(p.stat().st_size for p in usr.rglob("*") if p.is_file()) // 1024
        (control / "control").write_text(
            f"Package: {PACKAGE}\nVersion: {VERSION}\nSection: electronics\n"
            f"Priority: optional\nArchitecture: {arch}\n"
            "Maintainer: ZorroDJ <noreply@users.noreply.github.com>\n"
            f"Homepage: {HOMEPAGE}\nDepends: {depends}\n"
            "Conflicts: lt48uxp\nReplaces: lt48uxp\n"
            f"Installed-Size: {installed_size}\n"
            "Description: Free48 programmer software for LabTool-48 and LabTool-48UXP\n"
            " A native C and GTK 4 application with USB and parallel transports,\n"
            " based on LT48UXP by ashurbanipal-labs. Vendor device databases,\n"
            " USB firmware and other original resources must be supplied separately.\n")
        for name in ("postinst", "postrm"):
            script = control / name
            script.write_text(
                "#!/bin/sh\nset -e\n"
                "if command -v ldconfig >/dev/null; then ldconfig; fi\n"
                "if command -v udevadm >/dev/null; then udevadm control --reload-rules || true; fi\n")
            script.chmod(0o755)
        deb = out / f"{PACKAGE}_{VERSION}_{arch}.deb"
        run("dpkg-deb", "--root-owner-group", "--build", stage, deb)

        # Test extraction from the finished .deb, not merely the staging tree.
        extracted = temp / "extracted"
        run("dpkg-deb", "--extract", deb, extracted)
        extracted_version = json.loads(capture(
            extracted / "usr/bin/labtool48", "version", "--json"))
        if extracted_version["version"] != VERSION:
            raise RuntimeError("Extracted .deb CLI version mismatch")
        check_install_surface(extracted)

        portable = temp / "free48"
        shutil.copytree(usr, portable, symlinks=True)
        for name, binary in (("start-free48", "labtool48-gtk"), ("free48-cli", "labtool48")):
            launcher = portable / name
            launcher.write_text(
                '#!/bin/sh\nset -eu\nHERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)\n'
                'export LT48_NEW_DEVICE_LIB="$HERE/share/labtool48/NewDeviceLib"\n'
                'export LD_LIBRARY_PATH="$HERE/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"\n'
                f'exec "$HERE/bin/{binary}" "$@"\n')
            launcher.chmod(0o755)
        for name in ("README.md", "VERSION_HISTORY.md", "BUILD-INFO.json"):
            shutil.copy2(doc / name, portable / name)
        shutil.copytree(ROOT / "docs", portable / "docs",
                        ignore=shutil.ignore_patterns("*~", "__pycache__", "*.pyc"))
        run(portable / "free48-cli", "version", "--json")
        archive = out / f"free48-{VERSION}-{target}.tar.gz"
        with archive.open("wb") as raw:
            with gzip.GzipFile(filename="", mode="wb", fileobj=raw, mtime=epoch) as compressed:
                with tarfile.open(fileobj=compressed, mode="w") as tar:
                    tar.add(portable, arcname="free48")

        artifacts = {path.name: digest(path) for path in (deb, archive)}
        (out / "SHA256SUMS").write_text(
            "".join(f"{sha}  {name}\n" for name, sha in artifacts.items()))
        checks = {**build_info, "artifacts": artifacts, "checks": [
            "source completeness", "Release build and offline tests",
            "staged and extracted .deb CLI version", "NewDeviceLib validation",
            "project-only install surface", "portable CLI launcher",
        ]}
        (out / "PACKAGE-CHECKS.json").write_text(json.dumps(checks, indent=2) + "\n")
        print("Packages:", deb, archive)
        print("Built for:", host["PRETTY_NAME"], arch)
        print("No packages installed; no hardware operations performed.")


if __name__ == "__main__":
    main()
