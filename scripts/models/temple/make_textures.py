# Usage: python3 make_textures.py <output folder>
# Tileable textures for the temple (all generated, no outside images)
import numpy as np
from PIL import Image
import sys
out = sys.argv[1]
N = 1024
rng = np.random.default_rng(7)

def fbm(n, octaves=6, beta=2.0, seed=0):
    # Periodic noise: white noise filtered in frequency space (tiles seamlessly)
    r = np.random.default_rng(seed)
    f = np.fft.fftfreq(n)
    fx, fy = np.meshgrid(f, f)
    k = np.sqrt(fx**2 + fy**2); k[0, 0] = 1
    spec = (r.normal(size=(n, n)) + 1j*r.normal(size=(n, n))) / k**(beta/2)
    spec[0, 0] = 0
    img = np.real(np.fft.ifft2(spec))
    return (img - img.mean()) / img.std()

def save(name, rgb):
    Image.fromarray(np.clip(rgb, 0, 255).astype(np.uint8)).save(f"{out}/{name}", quality=90)

yy, xx = np.mgrid[0:N, 0:N]

# Sandstone ashlar: 8 courses of 4 blocks, each course shifted by half a
# block (running bond). All joints are evenly spaced and the pattern wraps
# in both directions, so the tiles meet without a seam or a sliver block.
grain = fbm(N, beta=1.6, seed=1)
blotch = fbm(N, beta=3.2, seed=2)
COURSES, BLOCKS, JOINT = 8, 4, 3
course_h, block_w = N // COURSES, N // BLOCKS
mortar = np.zeros((N, N)); tint = np.zeros((N, N))
for c in range(COURSES):
    y0 = c * course_h
    shift = (c % 2) * block_w // 2
    # Joints centred on the block edges (wrapping around the texture's edge)
    mortar[np.arange(y0 - JOINT // 2, y0 - JOINT // 2 + JOINT) % N, :] = 1
    for i in range(BLOCKS):
        x0 = shift + i * block_w
        cols = np.arange(x0, x0 + block_w) % N
        tint[y0:y0 + course_h, cols] = rng.normal(0, 0.06)
        mortar[y0:y0 + course_h, np.arange(x0 - JOINT // 2, x0 - JOINT // 2 + JOINT) % N] = 1
base = np.array([214, 196, 160], float)
stone = base * (1 + 0.04*grain[..., None] + 0.05*blotch[..., None] + 0.6*tint[..., None])
stone = stone * (1 - 0.22*mortar[..., None])
save("stone.jpg", stone)
# The same stone without joints, for mouldings, cornices, pedestals and the
# undersides, where blocks would look out of scale
save("stone_plain.jpg", base * (1 + 0.04*grain[..., None] + 0.05*blotch[..., None]))

# Column stone: the walls' stone without the block joints, with a drum joint
# every 1.5 units (the texture covers 3 x 3 units on the columns)
drum = np.zeros((N, N)); drum[(yy % (N // 2)) < 3] = 1
column = base * (1 + 0.04*grain[..., None] + 0.05*blotch[..., None])
column = column * (1 - 0.18*drum[..., None])
save("column.jpg", column)

# Marble: 8 x 8 units, warm white with soft grey veins
t = fbm(N, beta=3.8, seed=3)
veins = np.abs(np.sin((xx + yy*0.35) * 2*np.pi*3/N + 2.5*t))
veins = np.clip(1 - veins, 0, 1)**8
fine = fbm(N, beta=1.4, seed=4)
marble = np.array([232, 226, 212], float) * (1 + 0.025*fine[..., None]) \
    - veins[..., None] * np.array([90, 88, 80]) * 0.35
save("marble.jpg", marble)

# Roof tiles: 8 x 8 units, rows of 1 unit; v runs down the slope
row = N // 8
v = (yy % row) / row                 # 0 at top of a row, 1 at its lower edge
u = (xx % (N // 8)) / (N // 8)
shade = 0.75 + 0.35*v - 0.25*np.abs(u - 0.5)*2
shade[(yy % row) > row - 6] *= 0.55  # shadow under the next row's edge
shade[(xx % (N // 8)) < 4] *= 0.7    # gaps between tiles
var = np.zeros((N, N))
for r_ in range(8):
    for c_ in range(8):
        var[r_*row:(r_+1)*row, c_*(N//8):(c_+1)*(N//8)] = rng.normal(0, 0.07)
tiles = np.array([118, 56, 42], float) * (shade[..., None] + var[..., None] + 0.05*fbm(N, beta=1.5, seed=5)[..., None])
# dirt: soft dark patches, streaks running down the slope (v), grey lichen
dirt = np.clip(fbm(N, beta=3.0, seed=8), -1, 2.5) * 0.5 + 0.5
streak = fbm(N, beta=2.2, seed=9)
streak = np.real(np.fft.ifft2(np.fft.fft2(streak) * (np.abs(np.fft.fftfreq(N))[:, None] < 0.004)))
streak = (streak - streak.mean()) / (streak.std() + 1e-9)
lichen = np.clip(fbm(N, beta=2.4, seed=10) - 1.4, 0, 1)
tiles = tiles * (1 - 0.18*dirt[..., None] - 0.07*np.clip(streak, -2, 2)[..., None])
tiles = tiles * (1 - lichen[..., None]) + np.array([120, 120, 100]) * lichen[..., None]
save("tiles.jpg", tiles)

# Entablature band: covers its whole height (8 units) vertically, 8 units
# along. From the bottom: architrave in three steps, frieze, dentils, cornice.
f = np.ones((N, N))
zrow = (N - 1 - yy) / N              # 0 at the bottom, 1 at the top
def band(z0, z1, k): f[(zrow >= z0) & (zrow < z1)] = k
band(0.00, 0.10, 0.92); band(0.10, 0.20, 1.00); band(0.20, 0.33, 1.04)
band(0.33, 0.35, 0.70)               # moulding line
band(0.35, 0.66, 0.97)               # frieze
band(0.66, 0.68, 0.70)
dent = (zrow >= 0.70) & (zrow < 0.80)
f[dent] = np.where(((xx % 64) < 40)[dent], 1.06, 0.55)
band(0.80, 0.82, 0.75); band(0.82, 1.00, 1.05)
grain2 = fbm(N, beta=1.8, seed=6)
frieze = np.array([214, 196, 160], float) * (f[..., None] + 0.04*grain2[..., None])
save("frieze.jpg", frieze)
# Weathered gold for the tops of the columns: 1.5 x 1.5 units
g1 = fbm(N, beta=2.0, seed=11); g2 = fbm(N, beta=3.2, seed=12)
grime = np.clip(g2 * 0.35 + 0.15, 0, 1)
patina = np.clip(fbm(N, beta=2.6, seed=13) - 1.6, 0, 1) * 0.6
gold = np.array([186, 148, 70], float) * (1 + 0.10*g1[..., None])
gold = gold * (1.08 - 0.30*grime[..., None])
gold = gold * (1 - patina[..., None]) + np.array([110, 120, 90]) * patina[..., None]
save("gold.jpg", gold)
print("textures written")
