"""Host-side flashing safeguards. No serial access, pip, or hardware required."""

from contextlib import redirect_stdout
from io import StringIO
from pathlib import Path
from tempfile import TemporaryDirectory
from types import SimpleNamespace
import unittest
from unittest.mock import patch

from tools.usb_flash import flash


class FlashTests(unittest.TestCase):
    def setUp(self):
        folder = TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.here = Path(folder.name)
        for name in flash.IMAGES:
            (self.here / name).touch()
        output = redirect_stdout(StringIO())
        output.__enter__()
        self.addCleanup(output.__exit__, None, None, None)

    def test_usb_selection(self):
        dev = "/dev/cu.usbmodem101"
        ports = [
            SimpleNamespace(device=dev, vid=0x303A, description="StickS3"),
            SimpleNamespace(device="/dev/cu.Bluetooth", vid=None),
        ]
        self.assertEqual(flash.choose_port(ports, None), dev)
        self.assertRaises(ValueError, flash.choose_port, [], None)
        self.assertRaises(ValueError, flash.choose_port, ports, "COM7")
        ports.append(SimpleNamespace(device="COM5", vid=0x303A, description="StickS3"))
        self.assertRaises(ValueError, flash.choose_port, ports, None)
        self.assertEqual(flash.choose_port(ports, "COM5"), "COM5")

    def test_interlocks(self):
        port = SimpleNamespace(device="COM5", vid=0x303A, description="StickS3")
        fake_serial = SimpleNamespace(list_ports=SimpleNamespace(comports=lambda: [port]))
        modules = {"serial": SimpleNamespace(tools=fake_serial), "serial.tools": fake_serial}
        for answer, chip, size, calls in [
            ("", "ESP32-S3", 8, 0),
            ("flash", "ESP32-S3", 8, 0),
            ("FLASH", "ESP32-S2", 8, 1),
            ("FLASH", "ESP32-S3", 16, 1),
            ("FLASH", "ESP32-S3-PICO-1", 8, 2),
        ]:
            with self.subTest(answer=answer, chip=chip, size=size):
                output = f"Chip is {chip} (LGA56)\nDetected flash size: {size}MB\n"
                response = SimpleNamespace(returncode=0, stdout=output)
                with patch.dict("sys.modules", modules), \
                        patch("sys.argv", ["flash.py"]), \
                        patch.object(flash, "check_package", return_value="v0.4.0"), \
                        patch.object(flash, "prepare_environment", return_value=None), \
                        patch.object(flash, "HERE", self.here), \
                        patch("builtins.input", return_value=answer), \
                        patch("subprocess.run", return_value=response) as run:
                    if calls == 1:
                        self.assertRaises(ValueError, flash.main)
                    else:
                        self.assertEqual(flash.main(), 0)
                    self.assertEqual(run.call_count, calls)
                    if calls:
                        self.assertEqual(run.call_args_list[0].args[0][-1], "flash_id")
                    if calls == 2:
                        command = run.call_args.args[0]
                        self.assertEqual(command[-8:], [
                            "0x0", "bootloader.bin", "0x8000", "partitions.bin",
                            "0xe000", "boot_app0.bin", "0x10000", "firmware.bin",
                        ])
                        self.assertFalse({"--force", "--erase-all", "erase_flash"} & set(command))

    def test_dry_run_avoids_serial_and_dependencies(self):
        with patch("sys.argv", ["flash.py", "--dry-run"]), \
                patch.object(flash, "check_package", return_value="v0.4.0") as check, \
                patch.object(flash, "prepare_environment") as prepare, \
                patch.object(flash, "HERE", self.here), patch("subprocess.run") as run:
            self.assertEqual(flash.main(), 0)
            check.assert_called_once()
            prepare.assert_not_called()
            run.assert_not_called()


if __name__ == "__main__":
    unittest.main()
