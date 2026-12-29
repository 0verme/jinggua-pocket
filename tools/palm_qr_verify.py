"""Decode every Palm QR using the system libzbar and a C++17 host compiler.

Run with python3 tools/palm_qr_verify.py. No network, camera or device needed.
"""

import ctypes as c
import ctypes.util
import os
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory


ROOT = Path(__file__).resolve().parents[1]
# Render the actual firmware class with a 4-module border, 4 pixels/module.
RENDERER = r"""
#include <cstdio>
#include "jinggua/domain/offline_hexagram_code.h"
#include "jinggua/palm/qr.h"

int main() {
  using jinggua::palm::Qr;
  constexpr int edge = 4 * (Qr::kSize + 2 * Qr::kQuietZone);
  static_assert(edge == 132);
  unsigned char image[edge][edge];
  Qr qr;
  for (std::uint16_t n = 0; n < 4096; ++n) {
    char code[5]{};
    if (!jinggua::domain::formatOfflineHexagramCode(n, code, sizeof(code))
        || !qr.encode(code)) return 1;
    for (int y = 0; y < edge; ++y) {
      for (int x = 0; x < edge; ++x) {
        image[y][x] = qr.dark(x / 4 - Qr::kQuietZone,
                              y / 4 - Qr::kQuietZone) ? 0 : 255;
      }
    }
    if (std::fwrite(image, 1, sizeof(image), stdout) != sizeof(image)) return 1;
  }
}
"""


def verify(stream):
    path = ctypes.util.find_library("zbar")
    if not path:
        raise SystemExit("Please install libzbar to run the independent QR check.")
    lib = c.CDLL(path)
    ptr = c.c_void_p
    uint = c.c_uint

    def api(name, result, *args):
        fn = getattr(lib, "zbar_" + name)
        fn.restype, fn.argtypes = result, args
        return fn

    create = api("image_create", ptr)
    destroy = api("image_destroy", None, ptr)
    fmt = api("image_set_format", None, ptr, c.c_ulong)
    size = api("image_set_size", None, ptr, uint, uint)
    pixels = api("image_set_data", None, ptr, c.c_char_p, c.c_ulong, ptr)
    scan = api("scan_image", c.c_int, ptr, ptr)
    first = api("image_first_symbol", ptr, ptr)
    data = api("symbol_get_data", c.c_char_p, ptr)
    scanner = api("image_scanner_create", ptr)()
    try:
        for n in range(4096):
            frame = stream.read(132 * 132)
            if len(frame) != 132 * 132:
                raise RuntimeError(f"Missing frame for {n:04d}")
            image = create()
            try:
                fmt(image, int.from_bytes(b"Y800", "little"))
                size(image, 132, 132)
                pixels(image, frame, len(frame), None)
                if scan(scanner, image) != 1:
                    raise RuntimeError(f"Could not decode a single QR for {n:04d}")
                expected = f"https://jinggua.app/?code={n:04d}".encode("ascii")
                actual = data(first(image))
                if actual != expected:
                    raise RuntimeError(f"Expected {expected!r}, decoded {actual!r}")
            finally:
                destroy(image)
        if stream.read(1):
            raise RuntimeError("Unexpected additional frame data")
    finally:
        api("image_scanner_destroy", None, ptr)(scanner)


def main():
    with TemporaryDirectory() as tmp:
        exe = str(Path(tmp) / "render")
        subprocess.run(
            [os.environ.get("CXX", "c++"), "-std=c++17", "-O2", "-Iinclude",
             "src/palm/qr.cpp", "src/domain/offline_hexagram_code.cpp",
             "-x", "c++", "-", "-o", exe],
            cwd=ROOT, input=RENDERER, text=True, check=True,
        )
        with subprocess.Popen([exe], stdout=subprocess.PIPE) as renderer:
            verify(renderer.stdout)
            if renderer.wait() != 0:
                raise RuntimeError("Firmware QR renderer failed")
    print("libzbar decoded all 4096 firmware QR URLs at 132 x 132 px.")


if __name__ == "__main__":
    main()
