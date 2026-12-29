"""Create the 20 px Palm heading subset from NotoSerifCJK-Bold.ttc."""

import argparse
from pathlib import Path
import re

from PIL import ImageFont
from generate_font_assets import rasterize

ROOT = Path(__file__).resolve().parents[1]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("ttc", type=Path)
    args = parser.parse_args()
    # Face 2 of the upstream Noto CJK collection is Simplified Chinese.
    font = ImageFont.truetype(str(args.ttc), 20, index=2, layout_engine=ImageFont.Layout.BASIC)
    if "CJK SC" not in font.getname()[0]:
        raise ValueError("Use the Noto Serif CJK SC collection")
    data = (ROOT / "src/data/hexagrams.cpp").read_text(encoding="utf-8")
    names = re.findall(r'\{\d+, "([^"]+)"', data)
    if len(names) != 64:
        raise ValueError("Expected 64 King Wen names")
    chars = " 静心问筊圣阴笑0123456789" + "".join(names)
    payload, count, _, _ = rasterize(font, sorted(set(map(ord, chars))))
    (ROOT / "assets/palm/titles.vlw").write_bytes(payload)
    print(f"Palm headings: {count} glyphs, {len(payload)} bytes")


if __name__ == "__main__":
    main()
