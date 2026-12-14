#!/usr/bin/env python3
"""
Generate higher resolution replacement glyphs for Betrayal at Krondor's
bitmap fonts, for BaKGL's graphics overrides.

This is an optional, one-time step. Run it after putting the game data
(krondor.rmf and krondor.001) into your data folder:

    python3 scripts/generate_font_overrides.py --data data

It reads the fonts from your own copy of the game, smooths them with a
pixel-art scaler and writes one PNG per character to

    <data>/overrides/GAME.FNT/<character code>.PNG

Then set "GraphicsOverrides" in config.json to that overrides folder
(or pass --update-config config.json). BaKGL draws every replacement at
the size of the original character, so text layout does not change.

Nothing from the game is included in this script; the output is made
from, and only for, your own copy of the game. Don't distribute it.

Requires Pillow (python3 -m pip install pillow).

Smoothing methods (--method):
  epx     Scale2x/EPX: rounds every step, including deliberate corners
  stairs  like epx, but only rounds steps that continue as a diagonal,
          so right angles stay square (default)
  xbrz    the xBRZ pixel-art scaler; keeps corners and blends curves.
          Needs: python3 -m pip install git+https://github.com/ioistired/xbrz.py
"""

import argparse
import json
import re
import struct
import sys
from pathlib import Path

try:
    from PIL import Image, ImageFilter
except ImportError:
    sys.exit("This script needs Pillow: python3 -m pip install pillow")

# Fonts drawn as a single colour mask. SPELL.FNT has its own colours and
# is not handled here.
MASK_FONTS = ["GAME.FNT", "BOOK.FNT", "PUZZLE.FNT", "ALIEN.FNT"]

# ---------------------------------------------------------------------------
# Reading the game data
# ---------------------------------------------------------------------------

RMF_NAME = "krondor.rmf"
NAME_LENGTH = 13


def find_file(directory, name):
    """Case-insensitive lookup of a file in a directory."""
    for candidate in directory.iterdir():
        if candidate.name.lower() == name.lower():
            return candidate
    return None


def read_packed_resources(directory):
    """Map of resource name -> bytes, from krondor.rmf and krondor.001."""
    rmf_path = find_file(directory, RMF_NAME)
    if rmf_path is None:
        return {}
    rmf = rmf_path.read_bytes()
    pos = 4 + 2  # major, minor version
    packed_name = rmf[pos:pos + NAME_LENGTH].split(b"\0")[0].decode("ascii")
    pos += NAME_LENGTH
    (count,) = struct.unpack_from("<H", rmf, pos)
    pos += 2

    packed_path = find_file(directory, packed_name)
    if packed_path is None:
        sys.exit(f"{RMF_NAME} refers to {packed_name}, which is not in {directory}")
    packed = packed_path.read_bytes()

    resources = {}
    for _ in range(count):
        _hash, offset = struct.unpack_from("<II", rmf, pos)
        pos += 8
        if offset + NAME_LENGTH + 4 > len(packed):
            continue
        name = packed[offset:offset + NAME_LENGTH].split(b"\0")[0].decode("ascii", "replace")
        (size,) = struct.unpack_from("<I", packed, offset + NAME_LENGTH)
        start = offset + NAME_LENGTH + 4
        resources[name.upper()] = packed[start:start + size]
    return resources


def load_resource(directory, packed, name):
    loose = find_file(directory, name)
    if loose is not None:
        return loose.read_bytes()
    return packed.get(name.upper())


def decompress_rle(data, size):
    out = bytearray()
    pos = 0
    while pos < len(data) and len(out) < size:
        control = data[pos]
        pos += 1
        if control & 0x80:
            out += bytes([data[pos]]) * (control & 0x7F)
            pos += 1
        else:
            out += data[pos:pos + control]
            pos += control
    return bytes(out[:size])


def parse_font(data):
    """Returns (first_char, height, [(width, rows of 0/1)]), like bak/font.cpp."""
    tag = data.find(b"FNT:")
    if tag < 0:
        raise ValueError("no FNT tag")
    pos = tag + 8  # tag + block size
    version, _max_width, height, _baseline, first_char, num_chars = data[pos:pos + 6]
    pos += 6 + 2  # data length
    if data[pos] != 0x01:
        raise ValueError("expected RLE compressed font")
    (decompressed_size,) = struct.unpack_from("<I", data, pos + 1)
    glyph_data = decompress_rle(data[pos + 5:], decompressed_size)

    if version != 0xFF:
        raise ValueError(f"font version {version:#x} is not a 1-bit font")

    offsets = struct.unpack_from(f"<{num_chars}H", glyph_data, 0)
    start = 2 * num_chars
    glyphs = []
    for i in range(num_chars):
        width = glyph_data[start + i]
        p = start + num_chars + offsets[i]
        rows = []
        for _ in range(height):
            bits = glyph_data[p] << 8
            p += 1
            if width > 8:
                bits |= glyph_data[p]
                p += 1
            rows.append([(bits >> (15 - c)) & 1 for c in range(width)])
        glyphs.append((width, rows))
    return first_char, height, glyphs


# ---------------------------------------------------------------------------
# Scaling
# ---------------------------------------------------------------------------

def scale2x(grid):
    """Scale2x / EPX: doubles the size, rounding off diagonal steps while
    keeping hard pixel edges."""
    h, w = len(grid), len(grid[0])
    out = [[0] * (w * 2) for _ in range(h * 2)]

    def at(x, y):
        if 0 <= x < w and 0 <= y < h:
            return grid[y][x]
        return 0

    for y in range(h):
        for x in range(w):
            p = grid[y][x]
            a, b, c, d = at(x, y - 1), at(x + 1, y), at(x - 1, y), at(x, y + 1)
            e0 = a if (c == a and c != d and a != b) else p
            e1 = b if (a == b and a != c and b != d) else p
            e2 = c if (d == c and d != b and c != a) else p
            e3 = d if (b == d and b != a and d != c) else p
            out[2 * y][2 * x] = e0
            out[2 * y][2 * x + 1] = e1
            out[2 * y + 1][2 * x] = e2
            out[2 * y + 1][2 * x + 1] = e3
    return out


def stairs2x(grid):
    """Scale2x, but a corner is only rounded if it is part of a staircase,
    i.e. the diagonal continues past it. Single right angles (the end of a
    crossbar, the corner of an L) stay square."""
    h, w = len(grid), len(grid[0])
    out = [[0] * (w * 2) for _ in range(h * 2)]

    def at(x, y):
        if 0 <= x < w and 0 <= y < h:
            return grid[y][x]
        return 0

    # (sub-pixel offset, direction to the vertical neighbour, to the horizontal one)
    corners = [((0, 0), (0, -1), (-1, 0)),
               ((1, 0), (0, -1), (1, 0)),
               ((0, 1), (0, 1), (-1, 0)),
               ((1, 1), (0, 1), (1, 0))]

    for y in range(h):
        for x in range(w):
            p = grid[y][x]
            for (ox, oy), (ux, uy), (lx, ly) in corners:
                a = at(x + ux, y + uy)          # vertical neighbour
                c = at(x + lx, y + ly)          # horizontal neighbour
                value = p
                # The Scale2x condition for rounding this corner
                if a == c and a != p and c != at(x - ux, y - uy) and a != at(x - lx, y - ly):
                    if p:
                        # Cutting an outer corner: the diagonal must go on
                        # in at least one direction
                        continues = (at(x + ux - lx, y + uy - ly) == p
                                     or at(x + lx - ux, y + ly - uy) == p)
                    else:
                        # Filling an inner corner: the step must repeat
                        continues = (at(x + 2 * ux - lx, y + 2 * uy - ly) == a
                                     or at(x + 2 * lx - ux, y + 2 * ly - uy) == a)
                    if continues:
                        value = a
                out[2 * y + oy][2 * x + ox] = value
    return out


def nearest(grid, factor):
    return [[v for v in row for _ in range(factor)] for row in grid for _ in range(factor)]


def grid_to_image(grid):
    h, w = len(grid), len(grid[0])
    img = Image.new("L", (w, h))
    img.putdata([255 if v else 0 for row in grid for v in row])
    return img


def xbrz_scale(grid, factor):
    try:
        import xbrz
    except ImportError:
        sys.exit("--method xbrz needs the xbrz module:\n"
                 "    python3 -m pip install git+https://github.com/ioistired/xbrz.py")
    img = grid_to_image(grid).convert("RGBA")
    return xbrz.scale_pillow(img, factor).convert("L")


def upscale_glyph(rows, width, height, scale, smooth, soft, padding, method="stairs"):
    """rows: glyph pixels. Returns an alpha mask of (width*scale, height*scale)."""
    if width == 0 or height == 0:
        return Image.new("L", (max(width, 1) * scale, max(height, 1) * scale), 0)

    # Pad so the scaler sees empty space around the glyph
    padded = [[0] * (width + 2 * padding) for _ in range(padding)]
    padded += [[0] * padding + list(r) + [0] * padding for r in rows]
    padded += [[0] * (width + 2 * padding) for _ in range(padding)]

    if method == "xbrz" and smooth > 1:
        mask = xbrz_scale(padded, smooth)
        mask = mask.resize((mask.width * scale // smooth, mask.height * scale // smooth),
                           Image.NEAREST)
    else:
        step = stairs2x if method == "stairs" else scale2x
        grid = padded
        factor = 1
        while factor * 2 <= smooth:
            grid = step(grid)
            factor *= 2
        grid = nearest(grid, scale // factor)
        mask = grid_to_image(grid)
    if soft > 0:
        mask = mask.filter(ImageFilter.GaussianBlur(soft * scale / 8))

    p = padding * scale
    return mask.crop((p, p, p + width * scale, p + height * scale))


def mask_to_rgba(mask):
    """Black glyph, shape in the alpha channel (BaKGL sets the colour)."""
    rgba = Image.new("RGBA", mask.size, (0, 0, 0, 0))
    rgba.putalpha(mask)
    return rgba


# ---------------------------------------------------------------------------
# Output
# ---------------------------------------------------------------------------

def write_font(name, font, out_dir, args):
    first_char, height, glyphs = font
    font_dir = out_dir / name.upper()
    font_dir.mkdir(parents=True, exist_ok=True)
    written = 0
    for i, (width, rows) in enumerate(glyphs):
        if width == 0:
            continue
        mask = upscale_glyph(rows, width, height, args.scale, args.smooth, args.soft, 2, args.method)
        mask_to_rgba(mask).save(font_dir / f"{first_char + i}.PNG")
        written += 1
    return written


def write_preview(name, font, path, args):
    """Original vs result for the printable ASCII characters, side by side."""
    first_char, height, glyphs = font
    cells = [g for i, g in enumerate(glyphs) if 33 <= first_char + i <= 126 and g[0] > 0]
    cols = 16
    cell_w = max(w for w, _ in cells) + 2
    cell_h = height + 2
    rows_n = (len(cells) + cols - 1) // cols
    s = args.scale
    sheet = Image.new("RGB", (cols * cell_w * s * 2 + s * 4, rows_n * cell_h * s), "white")
    for n, (width, rows) in enumerate(cells):
        x = (n % cols) * cell_w * s
        y = (n // cols) * cell_h * s
        original = grid_to_image(nearest(rows, s))
        result = upscale_glyph(rows, width, height, s, args.smooth, args.soft, 2, args.method)
        for img, dx in ((original, 0), (result, cols * cell_w * s + s * 4)):
            black = Image.new("RGB", img.size, "black")
            sheet.paste(black, (x + dx, y), img)
    sheet.save(path)


def update_config(path, overrides):
    if not path.is_file():
        sys.exit(f"{path} does not exist. BaKGL reads config.json from the folder it is "
                 f"started in (or ~/bak), so copy the example there first, e.g.\n"
                 f"    cp config.json {path}")
    text = path.read_text()
    value = json.dumps(str(overrides))
    pattern = r'("GraphicsOverrides"\s*:\s*)"[^"]*"'
    if not re.search(pattern, text):
        sys.exit(f'No "GraphicsOverrides" entry in {path}; please add it to "Paths" by hand.')
    path.write_text(re.sub(pattern, lambda m: m.group(1) + value, text, count=1))
    print(f'Set "GraphicsOverrides" to {value} in {path}')


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--data", type=Path, required=True,
                        help="folder with krondor.rmf and krondor.001 (or extracted .FNT files)")
    parser.add_argument("--out", type=Path,
                        help="overrides folder to write to (default: <data>/overrides)")
    parser.add_argument("--fonts", nargs="+", default=["GAME.FNT"],
                        help=f"fonts to convert (default: GAME.FNT; supported: {' '.join(MASK_FONTS)})")
    parser.add_argument("--scale", type=int, default=8,
                        help="resolution of the replacements, times the original (default: 8)")
    parser.add_argument("--method", default="stairs", choices=["stairs", "epx", "xbrz"],
                        help="smoothing method (default: stairs, see above)")
    parser.add_argument("--smooth", type=int, default=4, choices=[1, 2, 3, 4, 5, 6],
                        help="smoothing factor; the rest is plain enlargement (default: 4). "
                             "epx/stairs: 1, 2 or 4. xbrz: 2 to 6")
    parser.add_argument("--soft", type=float, default=0.0,
                        help="soften edges, 0 = hard pixel edges (try 0.5 to 1.0)")
    parser.add_argument("--preview", type=Path,
                        help="only write a comparison image (original | result), no overrides")
    parser.add_argument("--update-config", type=Path,
                        help="set GraphicsOverrides in this config.json to the output folder")
    args = parser.parse_args()

    if args.scale % args.smooth:
        sys.exit("--scale must be a multiple of --smooth")
    if args.method != "xbrz" and args.smooth not in (1, 2, 4):
        sys.exit("--smooth must be 1, 2 or 4 for epx and stairs")

    data = args.data
    if not data.is_dir():
        sys.exit(f"{data} is not a folder")
    out = args.out or (data / "overrides")
    packed = read_packed_resources(data)

    for name in args.fonts:
        if name.upper() not in MASK_FONTS:
            sys.exit(f"{name}: only {', '.join(MASK_FONTS)} are supported")
        raw = load_resource(data, packed, name)
        if raw is None:
            sys.exit(f"{name} not found in {data} (needs krondor.rmf + krondor.001)")
        font = parse_font(raw)
        if args.preview:
            path = args.preview if len(args.fonts) == 1 else \
                args.preview.with_name(f"{args.preview.stem}-{name}{args.preview.suffix}")
            write_preview(name, font, path, args)
            print(f"Wrote preview {path}")
        else:
            count = write_font(name, font, out, args)
            print(f"{name}: wrote {count} characters to {out / name.upper()}")

    if not args.preview:
        if args.update_config:
            update_config(args.update_config, out.resolve())
        else:
            print(f'Now set "GraphicsOverrides": "{out.resolve()}" in config.json')


if __name__ == "__main__":
    main()
