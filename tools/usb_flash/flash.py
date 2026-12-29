"""静卦 Pocket · StickS3 USB 试烧工具。未确认前不会连入设备。"""

from __future__ import annotations

import argparse
import hashlib
import importlib.metadata
import os
from pathlib import Path
import re
import struct
import subprocess
import sys
import venv

HERE = Path(__file__).resolve().parent
IMAGES = {
    "bootloader.bin": 0x0000,
    "partitions.bin": 0x8000,
    "boot_app0.bin": 0xE000,
    "firmware.bin": 0x10000,
}
FILES = (*IMAGES, "flash.command", "flash.py", "README.md", "VERSION", "LICENSE", "OFL.txt", "NOTICES.txt")
# Arduino ESP32 2.0.17 tools/partitions/default_8MB.csv and boot_app0.bin
PARTITIONS = (
    ("nvs", 1, 2, 0x9000, 0x5000),
    ("otadata", 1, 0, 0xE000, 0x2000),
    ("app0", 0, 0x10, 0x10000, 0x330000),
    ("app1", 0, 0x11, 0x340000, 0x330000),
    ("spiffs", 1, 0x82, 0x670000, 0x180000),
    ("coredump", 1, 3, 0x7F0000, 0x10000),
)
BOOT_APP0_SHA256 = "f94c5d786a7a8fab06ac5d10e33bf37711a6697636dc037559ea19cc410a17f0"


def check_image(name, image, limit):
    # The extended ESP header stores the 16-bit target chip ID at byte 12.
    if (not 64 <= len(image) <= limit or image[0] != 0xE9
            or image[12:14] != b"\x09\x00" or not 1 <= image[1] <= 16):
        raise ValueError(f"{name} 超出分区范围或缺少有效的 ESP32-S3 镜像头")
    if image[3] >> 4 != 3:
        raise ValueError(f"{name} 的 Flash 容量标记不是 8 MB")
    if image[23] != 1 or hashlib.sha256(image[:-32]).digest() != image[-32:]:
        raise ValueError(f"{name} 内置 SHA-256 校验失败")
    # Require an ESP-IDF app descriptor at the first segment's data offset.
    is_app = image[32:36] == b"\x32\x54\xcd\xab"
    if is_app != (name == "firmware.bin"):
        raise ValueError(f"{name} 类型与写入地址不匹配")


def check_images(files):
    check_image("bootloader.bin", files["bootloader.bin"], 0x8000)
    check_image("firmware.bin", files["firmware.bin"], 0x330000)
    if hashlib.sha256(files["boot_app0.bin"]).hexdigest() != BOOT_APP0_SHA256:
        raise ValueError("boot_app0.bin 与已核对的双分区 OTA 初始化镜像不匹配")
    table = files["partitions.bin"]
    # Match the exact reviewed layout, including the MD5 record that the
    # ESP-IDF partition table format places after its 32-byte entries.
    entries = b"".join(
        struct.pack("<HBBII16sI", 0x50AA, kind, sub, off, size, name.encode(), 0)
        for name, kind, sub, off, size in PARTITIONS
    )
    digest = hashlib.md5(entries, usedforsecurity=False).digest()
    expected = entries + b"\xeb\xeb" + b"\xff" * 14 + digest
    if not len(expected) <= len(table) <= 0x1000 or table != expected.ljust(len(table), b"\xff"):
        raise ValueError("分区表与 StickS3 的 default_8MB.csv 不一致")


def checksums(files):
    return "".join(f"{hashlib.sha256(files[f]).hexdigest()}  {f}\n" for f in FILES)


def check_package(folder):
    files = {name: (folder / name).read_bytes() for name in FILES}
    if checksums(files) != (folder / "SHA256SUMS").read_text(encoding="ascii"):
        raise ValueError("SHA256SUMS 校验失败，请重新下载并完整解压")
    check_images(files)
    return files["VERSION"].decode("ascii").strip()


def prepare_environment():
    """Return the bundled venv interpreter or None when already running there."""
    folder = HERE / ".venv"
    if Path(sys.prefix).resolve() != folder.resolve():
        python = folder / ("Scripts/python.exe" if os.name == "nt" else "bin/python")
        if not python.is_file():
            print("在当前目录创建独立的 .venv 环境…", flush=True)
            venv.create(folder, with_pip=True)
        return python
    try:
        version = importlib.metadata.version("esptool")
    except importlib.metadata.PackageNotFoundError:
        version = ""
    if not re.match(r"^4\.(?:[89]|[1-9][0-9]+)(?:\.|$)", version):
        print("首次烧录需联网，将 esptool 4.x 安装到本目录的 .venv。", flush=True)
        subprocess.run([sys.executable, "-I", "-m", "pip", "--isolated", "install",
                        "--disable-pip-version-check", "esptool>=4.8,<5"], check=True)
    return None


def choose_port(ports, requested):
    candidates = {}
    for port in ports:
        # macOS exposes the same device as tty.* and cu.*. Prefer the latter.
        if sys.platform == "darwin" and port.device.startswith("/dev/tty."):
            continue
        if port.vid is not None or port.device.startswith(
            ("/dev/cu.usb", "/dev/ttyACM", "/dev/ttyUSB")
        ):
            candidates[port.device] = port.description
    for name, desc in sorted(candidates.items()):
        print(f"  {name}  {desc}")
    if requested:
        for name in candidates:
            if name == requested or (os.name == "nt" and name.upper() == requested.upper()):
                return name
        raise ValueError("指定端口不在 USB 串口列表中，请核对端口名称")
    if len(candidates) != 1:
        raise ValueError("请只连接一台 StickS3，或用 --port 指定上面的 USB 串口")
    return next(iter(candidates))


def write_command(port, baud):
    args = [sys.executable, "-I", "-m", "esptool", "--chip", "esp32s3",
            "--port", port, "--baud", str(baud), "--before", "no_reset",
            "--after", "hard_reset", "write_flash", "--flash_size", "8MB",
            "--flash_mode", "keep", "--flash_freq", "keep"]
    for name, offset in IMAGES.items():
        args.extend([hex(offset), name])
    return args


def probe(port):
    # Keep the same target in the ROM loader for the subsequent write.
    args = [sys.executable, "-I", "-m", "esptool", "--chip", "esp32s3",
            "--port", port, "--no-stub", "--after", "no_reset", "flash_id"]
    result = subprocess.run(args, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                            text=True, errors="replace", cwd=HERE)
    print(result.stdout, flush=True)
    if (result.returncode or not re.search(r"Chip is ESP32-S3\b", result.stdout)
            or not re.search(r"Detected flash size:\s*8\s*MB\b", result.stdout)):
        raise ValueError("未确认 ESP32-S3 和 8 MB Flash，已停止，未写入")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--dry-run", action="store_true", help="只检查包，不安装工具或接触设备")
    parser.add_argument("--port", help="指定唯一 USB 端口，如 /dev/cu.usbmodem101 或 COM5")
    parser.add_argument("--baud", type=int, default=460800, choices=[115200, 460800])
    args = parser.parse_args()
    if sys.version_info < (3, 9):
        parser.error("请使用 Python 3.9 或更新版本")
    version = check_package(HERE)
    if not args.dry_run:
        python = prepare_environment()
        if python:
            return subprocess.call([str(python), "-I", str(HERE / "flash.py"), *sys.argv[1:]])
    print(f"静卦 Pocket {version} · M5Stack StickS3 · ESP32-S3 · 8 MB")
    print("文件 SHA-256、镜像目标与分区表校验通过。")
    for name, offset in IMAGES.items():
        print(f"  0x{offset:04X}  {name}  {(HERE / name).stat().st_size:,} 字节")
    print("将覆盖引导程序、分区表和主应用，重置 OTA 启动选择，保留标准 NVS 区。")
    if args.dry_run:
        print("检查完成。没有联网、安装依赖、访问串口或写入设备。")
        return 0

    from serial.tools import list_ports

    print("可用的 USB 串口")
    port = choose_port(list_ports.comports(), args.port)
    print(f"烧录目标 {port}，波特率 {args.baud}。请确认实物型号和端口。")
    if input("输入大写 FLASH 后检查芯片并写入，按回车取消 > ").strip() != "FLASH":
        print("已取消，未写入。")
        return 0
    probe(port)
    check_package(HERE)
    subprocess.run(write_command(port, args.baud), cwd=HERE, check=True)
    print("烧录完成。若未自动重启，请轻按电源键复位。")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (EOFError, KeyboardInterrupt):
        sys.exit("\n已中断。若中断发生在写入期间，请重新完整烧录。")
    except (OSError, ValueError, subprocess.CalledProcessError, ImportError) as exc:
        sys.exit(f"已停止。{exc}\n请查看包内 README.md 排查。")
