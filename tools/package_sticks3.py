"""Package a verified four-image USB flash kit for JingGua Pocket."""

from __future__ import annotations

import argparse
import hashlib
import os
from pathlib import Path
import re
from tempfile import TemporaryDirectory
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo

from usb_flash import flash

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / ".pio" / "build" / "m5stack-sticks3"


def default_boot_app0(build):
    local = build / "boot_app0.bin"
    if local.is_file():
        return local
    core = Path(os.environ.get("PLATFORMIO_CORE_DIR", Path.home() / ".platformio"))
    packages = Path(os.environ.get("PLATFORMIO_PACKAGES_DIR", core / "packages"))
    return packages / "framework-arduinoespressif32/tools/partitions/boot_app0.bin"


def package(build, boot_app0, version, output):
    files = {}
    for name in flash.IMAGES:
        path = boot_app0 if name == "boot_app0.bin" else build / name
        files[name] = path.read_bytes()
    flash.check_images(files)
    banner = version.encode("ascii") + b"\0"
    app = files["firmware.bin"]
    if banner not in app or b"[Pocket] StickS3 v%s offline" not in app:
        raise ValueError("Expected the offline Pocket build with the requested version")
    for name in ("flash.command", "flash.py", "README.md"):
        files[name] = (flash.HERE / name).read_bytes()
    files["LICENSE"] = (ROOT / "LICENSE").read_bytes()
    files["OFL.txt"] = (ROOT / "assets/palm/OFL.txt").read_bytes()
    files["NOTICES.txt"] = (flash.HERE / "NOTICES.txt").read_bytes()
    files["VERSION"] = f"v{version}\n".encode("ascii")
    files["SHA256SUMS"] = flash.checksums(files).encode("ascii")
    output.parent.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=output.parent) as tmp:
        archive = Path(tmp) / "firmware.zip"
        with ZipFile(archive, "w") as zf:
            for name, data in files.items():
                entry = ZipInfo(name)  # Use deterministic metadata for identical builds.
                entry.create_system = 3
                entry.external_attr = (0o100755 if name == "flash.command" else 0o100644) << 16
                zf.writestr(entry, data, compress_type=ZIP_DEFLATED, compresslevel=9)
        unpacked = Path(tmp) / "check"
        with ZipFile(archive) as zf:
            zf.extractall(unpacked)
        flash.check_package(unpacked)
        digest = hashlib.sha256(archive.read_bytes()).hexdigest()
        archive.replace(output)
    output.with_suffix(".zip.sha256").write_bytes(f"{digest}  {output.name}\n".encode())
    print(f"Verified StickS3 v{version} USB package: {output}")
    print(f"SHA-256: {digest}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--version", default="0.4.0", help="Numeric version, e.g. 0.4.0")
    parser.add_argument("--build-dir", type=Path, default=BUILD)
    parser.add_argument("--boot-app0", type=Path, help="Arduino ESP32 boot_app0.bin")
    parser.add_argument("--output", type=Path, help="Output .zip path")
    args = parser.parse_args()
    if not re.fullmatch(r"(?:0|[1-9][0-9]*)(?:\.(?:0|[1-9][0-9]*)){2}", args.version):
        parser.error("Use a numeric major.minor.patch version")
    output = args.output or ROOT / "build" / f"sticks3-usb-flash-v{args.version}.zip"
    if output.suffix != ".zip":
        parser.error("--output must end in .zip")
    try:
        package(args.build_dir, args.boot_app0 or default_boot_app0(args.build_dir),
                args.version, output)
    except (OSError, ValueError) as exc:
        parser.error(str(exc))


if __name__ == "__main__":
    main()
