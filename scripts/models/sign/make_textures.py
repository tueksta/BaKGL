# Usage: python3 make_textures.py <output folder>
# Textures for the town marker stone (all generated, no outside images):
#   sign_stone.jpg  dirty whitish limestone with lichen, tileable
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
FACE_W, FACE_H = 0.51, 1.20

def streaks(seed, rows=48):
    """Noise stretched downwards (rain stains), periodic in both directions."""
    small = fbm(N, beta=2.2, seed=seed)[::N // rows]          # rows x N
    y = np.arange(N) * rows / N
    i0 = np.floor(y).astype(int); t = (y - i0)[:, None]
    return small[i0 % rows] * (1 - t) + small[(i0 + 1) % rows] * t

# --- stone: unkept for centuries: stained, pitted, lichen ------------------
grain = fbm(N, beta=1.4, seed=11)
blotch = fbm(N, beta=3.0, seed=12)
lichen_n = fbm(N, beta=2.6, seed=13)
lichen2_n = fbm(N, beta=2.8, seed=14)
pits = fbm(N, beta=0.6, seed=15)
stain = streaks(16)
# whitish limestone, but dirty: grime blotches and streaks
base = np.array([228, 223, 210], float)
stone = base * (1 + 0.07 * grain[..., None] + 0.16 * blotch[..., None])
stone *= (1 - 0.22 * np.clip(fbm(N, beta=2.4, seed=17) - 0.3, 0, 2)[..., None] / 2)   # grime
stone *= (1 - 0.25 * np.clip(stain, 0, 2.5) / 2.5)[..., None]    # dark rain streaks
stone *= (1 - 0.35 * np.clip((pits - 2.2) * 2, 0, 1))[..., None]  # pitting
for noise, threshold, colour, amount in ((lichen_n, 0.7, (118, 132, 92), 0.6),    # grey-green
                                        (lichen2_n, 1.3, (150, 148, 90), 0.55)):  # yellowish
    m = np.clip((noise - threshold) * 1.2, 0, 1)[..., None]
    stone = stone * (1 - amount * m) + np.array(colour) * amount * m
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

# --- worn and filled with dirt: lines broken, grooves packed with earth ------
def noise_wh(seed, beta):
    """Noise (mean 0, sd 1) at the face texture's size."""
    n = fbm(N, beta=beta, seed=seed)
    return np.asarray(Image.fromarray(n.astype(np.float32)).resize((W, H), Image.BILINEAR), float)

# The sign stays readable, the runes are nearly gone: below the sign more
# of the lines is worn away and the grooves are fuller
runes = (np.arange(H) > band_top - groove * 2)[:, None]
mask *= np.clip((noise_wh(21, 2.4) + np.where(runes, -0.2, 1.8)) * 1.2, 0, 1)
fill = np.clip(np.where(runes, 0.95, 0.55) + 0.25 * noise_wh(22, 1.8), 0, 1)

# --- carved look: depth from the blurred mask, lit from the upper left -------
depth = np.asarray(Image.fromarray((mask * 255).astype(np.uint8))
                   .filter(ImageFilter.GaussianBlur(groove * 0.2)), float) / 255
gy, gx = np.gradient(depth)
light = (-0.6, -0.8)                   # light from the upper left, in image x, y
# the groove wall facing the light is bright, the other in shadow
# (weak: the grooves are mostly filled up)
shade = 1 + 14.0 * (1 - 0.8 * fill) * (gx * light[0] + gy * light[1])
# stone at the same density as sign_stone.jpg on the sides
stone_img = Image.fromarray(np.clip(stone, 0, 255).astype(np.uint8))
crop = stone_img.crop((0, 0, round(N * FACE_W / STONE_TILE), round(N * FACE_H / STONE_TILE)))
face = np.asarray(crop.resize((W, H), Image.LANCZOS), float) * np.clip(shade, 0.4, 1.4)[..., None]
# earth packed into the grooves, a little darker and browner than the stone
dirt = np.array([132, 120, 98], float)
d = (depth * fill)[..., None]
face = face * (1 - 0.6 * d) + dirt * 0.6 * d
# the rune band darker (grime holds in the rougher, worked surface)
y = np.arange(H)[:, None]; x = np.arange(W)[None, :]
inside = (np.clip((y - (band_top - groove)) / groove, 0, 1) * np.clip((band_top + band_h + groove - y) / groove, 0, 1)
          * np.clip((x - W * 0.08) / groove, 0, 1) * np.clip((W * 0.92 - x) / groove, 0, 1))
face *= (1 - 0.18 * inside)[..., None]
# grime collecting towards the ground
face *= (1 - 0.2 * (np.arange(H) / H) ** 2)[:, None, None]
texgen.save(f"{out}/sign_face.jpg", face)
print("textures written")
