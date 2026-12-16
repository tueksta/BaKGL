# Usage: python3 make_textures.py <output folder>
# Textures for the town marker stone (all generated, no outside images):
#   sign_stone.jpg  weathered grey stone with lichen, tileable
#   sign_face.jpg   one side of the pillar: the same stone with a carved
#                   settlement sign (a ring with a crossroads, the old map
#                   sign for a town) and a band of invented runes below it
import math, os, sys
import numpy as np
import cairocffi as cairo
from PIL import Image, ImageFilter
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common"))
import texgen
from texgen import fbm

out = sys.argv[1]
N = 1024
# Units of the stone texture per repeat and the size of a pillar side, as in
# build_sign.py (the face texture samples the stone at the same density)
STONE_TILE = 1.5
FACE_W, FACE_H = 0.70, 0.84

# --- stone: grey with a warm tint, fine grain, blotches, lichen ------------
grain = fbm(N, beta=1.4, seed=11)
blotch = fbm(N, beta=3.0, seed=12)
lichen_n = fbm(N, beta=2.6, seed=13)
base = np.array([168, 162, 150], float)
stone = base * (1 + 0.06 * grain[..., None] + 0.08 * blotch[..., None])
lichen = np.clip((lichen_n - 1.3) * 1.5, 0, 1)[..., None]       # sparse patches
stone = stone * (1 - 0.45 * lichen) + np.array([120, 140, 105]) * 0.45 * lichen
texgen.save(f"{out}/sign_stone.jpg", stone)

# --- carving mask, drawn with cairo at the face's proportions ------------------
W = 864
H = round(W * FACE_H / FACE_W)
surface = cairo.ImageSurface(cairo.FORMAT_A8, W, H)
cr = cairo.Context(surface)
cr.set_line_cap(cairo.LINE_CAP_ROUND)
cr.set_line_join(cairo.LINE_JOIN_ROUND)
groove = W * 0.035                     # carved line width

# The sign: a ring with a crossroads through it (the old map sign for a town)
cx, cy, r = W / 2, H * 0.32, W * 0.27
cr.set_line_width(groove)
cr.arc(cx, cy, r, 0, 2 * math.pi)
cr.stroke()
for dx, dy in ((1, 0), (0, 1)):
    cr.move_to(cx - dx * r, cy - dy * r)
    cr.line_to(cx + dx * r, cy + dy * r)
    cr.stroke()

# Runes: an invented script (angular strokes on a stem, no letters of any
# real alphabet intended), one row between two carved rules
rng = np.random.default_rng(5)
band_top, band_h = H * 0.66, H * 0.22
cr.set_line_width(groove * 0.8)
for y in (band_top, band_top + band_h):
    cr.move_to(W * 0.12, y); cr.line_to(W * 0.88, y); cr.stroke()
glyphs = 4
gw = W * 0.76 / glyphs
strokes = [  # (x0, y0, x1, y1) in a glyph box 0..1, stem at x 0.5
    (0.5, 0.0, 0.85, 0.3), (0.5, 0.0, 0.15, 0.3), (0.5, 0.35, 0.85, 0.6),
    (0.5, 0.35, 0.15, 0.6), (0.5, 0.65, 0.85, 1.0), (0.15, 0.5, 0.85, 0.5),
    (0.85, 0.0, 0.85, 0.45), (0.15, 0.55, 0.15, 1.0),
]
seen = set()
for g in range(glyphs):
    while True:
        pick = tuple(sorted(rng.choice(len(strokes), size=rng.integers(2, 4), replace=False)))
        if pick not in seen:
            seen.add(pick); break
    x0 = W * 0.12 + g * gw + gw * 0.2
    y0 = band_top + band_h * 0.15
    bw, bh = gw * 0.6, band_h * 0.7
    cr.move_to(x0 + 0.5 * bw, y0); cr.line_to(x0 + 0.5 * bw, y0 + bh); cr.stroke()
    for k in pick:
        a, b, c, d = strokes[k]
        cr.move_to(x0 + a * bw, y0 + b * bh); cr.line_to(x0 + c * bw, y0 + d * bh); cr.stroke()
surface.flush()
mask = np.ndarray((H, surface.get_stride()), np.uint8, surface.get_data())[:, :W] / 255.0

# --- carved look: depth from the blurred mask, lit from the upper left -------
depth = np.asarray(Image.fromarray((mask * 255).astype(np.uint8))
                   .filter(ImageFilter.GaussianBlur(groove * 0.2)), float) / 255
gy, gx = np.gradient(depth)
light = (-0.6, -0.8)                   # light from the upper left, in image x, y
# the groove wall facing the light is bright, the other in shadow
shade = 1 + 14.0 * (gx * light[0] + gy * light[1])
shade *= 1 - 0.25 * depth              # the groove floors are darker
# stone at the same density as sign_stone.jpg on the sides
stone_img = Image.fromarray(np.clip(stone, 0, 255).astype(np.uint8))
crop = stone_img.crop((0, 0, round(N * FACE_W / STONE_TILE), round(N * FACE_H / STONE_TILE)))
face = np.asarray(crop.resize((W, H), Image.LANCZOS), float) * np.clip(shade, 0.4, 1.4)[..., None]
texgen.save(f"{out}/sign_face.jpg", face)
print("textures written")
