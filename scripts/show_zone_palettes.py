#!/usr/bin/env python3
"""Show the colour palettes of all zones (Z01.PAL to Z12.PAL) as one image.

Reads the palettes from your own copy of the game (krondor.rmf/.001 or loose
.PAL files) and writes a PNG with one row per zone, 256 colours each, plus
an index ruler. Also lists the colours in which a chosen zone differs most
from zone 1, to find zone specific colours such as the sky.

Usage:
    python3 scripts/show_zone_palettes.py data /tmp/zone-palettes.png [--compare 9]
"""

import argparse
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from generate_font_overrides import read_packed_resources, load_resource  # noqa: E402

from PIL import Image, ImageDraw


def parse_palette(data):
    """BaK palette: a 'VGA:' chunk of 6 bit RGB triples."""
    pos = data.find(b"VGA:")
    if pos < 0:
        return None
    (size,) = struct.unpack_from("<I", data, pos + 4)
    size &= 0x7FFFFFFF
    raw = data[pos + 8:pos + 8 + size]
    return [tuple(min(255, c << 2) for c in raw[i:i + 3]) for i in range(0, len(raw) - 2, 3)]


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("data", type=Path, help="folder with krondor.rmf")
    parser.add_argument("output", type=Path, help="PNG to write")
    parser.add_argument("--compare", type=int, default=9,
                        help="zone to compare with zone 1 (default 9, Timirianya)")
    args = parser.parse_args()

    packed = read_packed_resources(args.data)
    palettes = {}
    for zone in range(1, 13):
        data = load_resource(args.data, packed, f"Z{zone:02d}.PAL")
        if data:
            palettes[zone] = parse_palette(data)

    if not palettes:
        sys.exit("No zone palettes found")

    cell, label = 6, 40
    width = label + 256 * cell
    height = 14 + 12 * (cell * 3)
    image = Image.new("RGB", (width, height), (30, 30, 30))
    draw = ImageDraw.Draw(image)
    for i in range(0, 256, 16):
        draw.text((label + i * cell, 0), str(i), fill=(200, 200, 200))
    for row, zone in enumerate(sorted(palettes)):
        y = 14 + row * cell * 3
        draw.text((2, y + 2), f"Z{zone:02d}", fill=(220, 220, 220))
        for i, colour in enumerate(palettes[zone]):
            x = label + i * cell
            draw.rectangle([x, y, x + cell - 1, y + cell * 3 - 2], fill=colour)
    image.save(args.output)
    print(f"Wrote {args.output}")

    base, other = palettes.get(1), palettes.get(args.compare)
    if base and other:
        diffs = sorted(
            ((sum(abs(a - b) for a, b in zip(base[i], other[i])), i)
             for i in range(min(len(base), len(other)))),
            reverse=True)
        print(f"Colours where Z{args.compare:02d} differs most from Z01:")
        for diff, i in diffs[:24]:
            if diff == 0:
                break
            print(f"  index {i:3d}: Z01 {base[i]}  Z{args.compare:02d} {other[i]}")


if __name__ == "__main__":
    main()
