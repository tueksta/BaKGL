# Builds a simple Roman podium temple for BaKGL (overrides/models/temple.glb).
# Usage: blender -b -P build_temple.py -- <texture folder> <out.blend> <out.glb>
# Units: 1 = 100 game world units = the party's eye height. Blender axes as
# in the game's model: z up, ground at z = 0. Built along x with the entrance
# at +x, then turned so that it matches the original: the long side along y,
# entrance at -y, 13.5 wide (x -6.75 to 6.75), y -13 to 10.75, ridge at 10.5.
import bpy, bmesh, math, os, sys
from mathutils import Vector
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common"))
import blendkit
from blendkit import bake_ao, save

tex_dir, out_blend, out_glb = sys.argv[-3], sys.argv[-2], sys.argv[-1]

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene

# --- dimensions ------------------------------------------------------------
X_BACK, X_FRONT = -10.75, 13.0
HALF_W = 6.75
Z_FOOT = -2.0              # foundation below ground, for slopes
Z_PODIUM = 1.0             # floor of the temple
STEPS = 4
STAIR_X = X_FRONT - 0.6 * STEPS   # podium front; the stairs run to X_FRONT
STAIR_HALF_W = 5.2
Z_COL_TOP = 7.0            # top of the capitals
Z_ENT_TOP = 8.0            # top of the entablature
Z_RIDGE = 10.5
COL_Y = [-5.4, -1.8, 1.8, 5.4]
COL_X = [9.95 - 3.87 * k for k in range(6)]   # 9.95 .. -9.4
CELLA_FRONT = COL_X[2]     # porch: the first two column rows stand free
CELLA_BACK = COL_X[-1]

# --- materials -----------------------------------------------------------------
def material(name, image=None, color=(1, 1, 1, 1)):
    return blendkit.material(name, image and f"{tex_dir}/{image}", color)

MAT = {
    "stone": material("Stone", "stone.jpg"),          # walls and floor, with joints
    "plain": material("Plain stone", "stone_plain.jpg"),  # details, without
    "marble": material("Column stone", "column.jpg"),
    "tiles": material("Roof tiles", "tiles.jpg"),
    "frieze": material("Entablature", "frieze.jpg"),
    "door": material("Doorway", None, (0.05, 0.04, 0.035, 1)),
    "gold": material("Weathered gold", "gold.jpg"),
}
# Units covered by one texture repeat
TILE = {"stone": 6.0, "plain": 6.0, "marble": 3.0, "tiles": 3.0, "frieze": 3.0, "door": 3.0, "gold": 1.5}

AO_GRID = 0.6        # largest edge after splitting for the AO bake, units

Part = blendkit.parts(MAT, TILE)

# --- podium and stairs
# (one course of blocks from the ground to the cornice, see below) ---------------------------------------------------------
podium = Part("Podium")
CT = 0.2   # podium cornice
# The walls show one course of blocks up to the cornice, the joint under the
# cornice; the course reaches 0.4 into the ground, so no joint shows where
# the ground lies a little lower. Blocks as long as on the steps.
COURSE = Z_PODIUM - CT + 0.4
STONE_TILE = 8 * (Z_PODIUM - CT)
podium.courses["stone"] = (STONE_TILE, 8 * COURSE, Z_PODIUM - CT)
podium.box(X_BACK + 0.15, STAIR_X, -HALF_W + 0.15, HALF_W - 0.15, Z_FOOT, Z_PODIUM - CT, "stone")
podium.box(X_BACK, STAIR_X + 0.1, -HALF_W, HALF_W, Z_PODIUM - CT, Z_PODIUM, "plain",
           top="stone")   # cornice; its top is the porch floor
podium.box(X_BACK, STAIR_X, -HALF_W, HALF_W, Z_FOOT, 0.25, "plain")                    # plinth
for s_ in (-1, 1):   # cheek walls beside the stairs, with a pedestal on top
    y0, y1 = sorted((s_ * STAIR_HALF_W, s_ * (HALF_W - 0.15)))
    podium.box(STAIR_X, X_FRONT, y0, y1, Z_FOOT, Z_PODIUM - CT, "stone")
    # (from the podium cornice's edge: overlapping it, the two tops at the
    # same height would flicker)
    podium.box(STAIR_X + 0.1, X_FRONT, y0 - 0.15 * (s_ < 0), y1 + 0.15 * (s_ > 0),
               Z_PODIUM - CT, Z_PODIUM, "plain")
    px0, px1, py0, py1 = X_FRONT - 1.3, X_FRONT - 0.2, y0 + 0.2, y1 - 0.2
    z = Z_PODIUM
    podium.bevel_box(px0 - 0.1, px1 + 0.1, py0 - 0.1, py1 + 0.1, z, z + 0.15, "plain", 0.04)        # base
    podium.bevel_box(px0, px1, py0, py1, z + 0.15, z + 1.15, "plain", 0.05)                          # body
    podium.bevel_box(px0 - 0.06, px1 + 0.06, py0 - 0.06, py1 + 0.06, z + 1.15, z + 1.25, "plain", 0.03)
    podium.bevel_box(px0 - 0.14, px1 + 0.14, py0 - 0.14, py1 + 0.14, z + 1.25, z + 1.4, "plain", 0.05)  # cap
depth = (X_FRONT - STAIR_X) / STEPS
rise = Z_PODIUM / STEPS
# Each step is one course of blocks: on the tread the course runs from the
# nose back to the riser above (the joint there), the riser shows the same
# blocks' front, so the vertical joints run on over the nose. Courses
# alternate (running bond) from step to step.
COURSE_V = 1 / 8                 # one course in the stone texture's v
def step_uv(nose, top, course):
    v0 = course * COURSE_V + 0.02 * COURSE_V       # just past the joint
    def tread(p):
        return (p[1] / STONE_TILE, v0 + (nose - p[0]) / depth * 0.98 * COURSE_V)
    def riser(p):
        # (v from the nose the same way as on the tread: down the riser it
        # stays inside the course, clear of the next joint)
        return (p[1] / STONE_TILE, v0 + (top - p[2]) / STONE_TILE)
    return tread, riser

for k in range(STEPS):
    # The top step starts at the podium cornice's edge (same height: they
    # must not overlap), the others at the podium's face
    start = STAIR_X + 0.1 if k == STEPS - 1 else STAIR_X
    nose, z0, z1 = X_FRONT - depth * k, Z_FOOT if k == 0 else rise * k, rise * (k + 1)
    y0, y1 = -STAIR_HALF_W, STAIR_HALF_W
    tread, riser = step_uv(nose, z1, k)
    podium.face([(start, y0, z1), (nose, y0, z1), (nose, y1, z1), (start, y1, z1)], "stone", uv=tread)
    podium.face([(nose, y0, z0), (nose, y1, z0), (nose, y1, z1), (nose, y0, z1)], "stone", uv=riser)
    # ends, behind the stair walls (the back is against the podium)
    podium.face([(start, y0, z0), (nose, y0, z0), (nose, y0, z1), (start, y0, z1)], "plain")
    podium.face([(nose, y1, z0), (start, y1, z0), (start, y1, z1), (nose, y1, z1)], "plain")
podium.finish()

# --- cella (closed hall) with its doorway --------------------------------------
cella = Part("Cella")
# 8 whole courses from the porch floor to the top of the wall
cella.courses["stone"] = (Z_COL_TOP - Z_PODIUM, Z_COL_TOP - Z_PODIUM, Z_PODIUM)
# (its top is under the entablature: left out, it would fight with the
# entablature's underside)
cella.box(CELLA_BACK, CELLA_FRONT, -COL_Y[-1], COL_Y[-1], Z_PODIUM, Z_COL_TOP, "stone",
          skip_top=True)
# door frame: two steps around the opening, a lintel moulding on top
DX = CELLA_FRONT
for s_ in (-1, 1):
    y0, y1 = sorted((s_ * 1.05, s_ * 1.45))
    cella.bevel_box(DX, DX + 0.12, y0, y1, Z_PODIUM, 4.8, "plain", 0.03)
    y0, y1 = sorted((s_ * 1.05, s_ * 1.25))
    cella.bevel_box(DX + 0.12, DX + 0.2, y0, y1, Z_PODIUM, 4.8, "plain", 0.025)
cella.bevel_box(DX, DX + 0.12, -1.45, 1.45, 4.8, 5.15, "plain", 0.03)            # head
cella.bevel_box(DX + 0.12, DX + 0.2, -1.25, 1.25, 4.8, 4.95, "plain", 0.025)
cella.bevel_box(DX, DX + 0.22, -1.65, 1.65, 5.15, 5.3, "plain", 0.04)            # lintel cornice
cella.bevel_box(DX, DX + 0.3, -1.75, 1.75, 5.3, 5.42, "plain", 0.04)
cella.box(DX + 0.01, DX + 0.03, -1.05, 1.05, Z_PODIUM, 4.8, "door")
cella.finish()

# --- columns -------------------------------------------------------------------
cols = Part("Columns")
def column(x, y):
    z = Z_PODIUM
    R0, R1 = 0.42, 0.36            # shaft radius at the bottom and the top
    top = Z_COL_TOP - 0.85         # where the shaft meets the capital
    cols.box(x - 0.6, x + 0.6, y - 0.6, y + 0.6, z, z + 0.18, "marble")       # plinth
    # base mouldings: large ring, hollow, small ring, fillet
    for z0, z1, ra, rb in ((0.18, 0.30, 0.56, 0.52), (0.30, 0.36, 0.47, 0.46),
                           (0.36, 0.44, 0.50, 0.47), (0.44, 0.50, 0.45, R0)):
        cols.frustum(x, y, z + z0, z + z1, ra, rb, "marble", cap=False)
    cols.frustum(x, y, z + 0.50, top, R0, R1, "marble", cap=False)            # shaft
    # neck rings below the capital; the upper one gilded
    for z0, z1, ra, rb, mat in ((0.00, 0.06, R1, R1 + 0.05, "marble"),
                                (0.06, 0.12, R1 + 0.05, R1, "marble"),
                                (0.15, 0.24, R1, R1 + 0.07, "gold"),
                                (0.24, 0.31, R1 + 0.07, R1, "gold")):
        cols.frustum(x, y, top + z0, top + z1, ra, rb, mat, cap=False)
    cols.frustum(x, y, top + 0.31, Z_COL_TOP - 0.2, R1, 0.55, "marble", cap=False)  # capital
    cols.bevel_box(x - 0.62, x + 0.62, y - 0.62, y + 0.62, Z_COL_TOP - 0.2, Z_COL_TOP, "marble", 0.04,
                   skip_top=True)  # abacus (its top is under the entablature)
for x in COL_X:
    for y in (COL_Y[0], COL_Y[-1]):
        column(x, y)
for y in COL_Y[1:-1]:
    column(COL_X[0], y)          # front row
    column(COL_X[-1], y)         # back row, half in the cella wall
cols.finish()

# --- entablature and roof ----------------------------------------------------------
ent = Part("Entablature")
ex0, ex1 = COL_X[-1] - 0.65, COL_X[0] + 0.65
ey = COL_Y[-1] + 0.65
ENT_CORNICE = 0.15
ent.vbands["frieze"] = (Z_COL_TOP, Z_ENT_TOP - ENT_CORNICE - Z_COL_TOP)
ent.box(ex0, ex1, -ey, ey, Z_COL_TOP, Z_ENT_TOP - ENT_CORNICE, "frieze", top="plain",
        skip_bottom=False, bottom="plain")   # the porch ceiling in plain stone
ent.box(ex0 - 0.15, ex1 + 0.15, -(ey + 0.25), ey + 0.25, Z_ENT_TOP - ENT_CORNICE, Z_ENT_TOP, "plain")
# Pediments: the triangles at both ends, set back a little under the roof
zr = Z_RIDGE - 0.17
for x, out in ((ex1 - 0.25, 1), (ex0 + 0.25, -1)):
    # Tympanum, set back: in horizontal strips, not one big triangle, so the
    # baked shading has points inside it (see split_long_edges)
    rows = math.ceil((zr - Z_ENT_TOP) / AO_GRID)
    half = lambda z: ey * (zr - z) / (zr - Z_ENT_TOP)
    for i in range(rows):
        za = Z_ENT_TOP + (zr - Z_ENT_TOP) * i / rows
        zb = Z_ENT_TOP + (zr - Z_ENT_TOP) * (i + 1) / rows
        pts = [(x, -half(za), za), (x, half(za), za)]
        pts += [(x, 0, zb)] if i == rows - 1 else [(x, half(zb), zb), (x, -half(zb), zb)]
        # Shaded evenly: the moulding's shadow on it varies too fast for
        # the corner points (stripes and a light patch at the top)
        ent.face(pts if out > 0 else pts[::-1], "plain", flat_ao=True)
    # Moulding around the triangle, in two steps, mitred at the corners.
    # Its slopes follow the roof's, the outer edge 0.05 under the roof
    # (z_eave and eave as in the roof below), so it cannot poke through;
    # the base runs along the top of the cornice.
    roof_k = (Z_RIDGE - (Z_ENT_TOP - 0.05)) / HALF_W     # roof rise per unit
    zb = Z_ENT_TOP + 0.08
    zc = Z_RIDGE - 0.05 - 0.16 * math.hypot(1, roof_k)  # centre line at the top
    y_corner = (zc - zb) / roof_k
    corners = [(-y_corner, zb), (y_corner, zb), (0, zc)]
    for depth, hw, y_end in ((0.17, 0.16, ey), (0.24, 0.07, ey - 0.05)):
        ent.mitred_frame(x, out, corners, hw, depth, y_end, "plain")
ent.finish()

roof = Part("Roof")
rx0, rx1 = ex0 - 0.25, ex1 + 0.25
eave = HALF_W
z_eave = Z_ENT_TOP - 0.05
EDGE = 0.12
# v of the tiles runs down the slope, so rows lie along the building
slope_len = math.hypot(eave, Z_RIDGE - z_eave)
def roof_uv(side):
    def uv(p):
        d = (abs(p[1]) / eave) * slope_len
        return (p[0] / TILE["tiles"], d / TILE["tiles"])
    return uv
for s in (-1, 1):
    pts = [(rx0, 0, Z_RIDGE), (rx1, 0, Z_RIDGE), (rx1, s * eave, z_eave), (rx0, s * eave, z_eave)]
    roof.face(pts if s > 0 else [pts[1], pts[0], pts[3], pts[2]], "tiles", uv=roof_uv(s))
    # underside of the eaves and the raking edges, in stone
    edge = [(rx0, s * eave, z_eave), (rx1, s * eave, z_eave),
            (rx1, s * eave, z_eave - EDGE), (rx0, s * eave, z_eave - EDGE)]
    roof.face(edge if s > 0 else edge[::-1], "plain")
for x, s in ((rx1, 1), (rx0, -1)):   # thin raking cornice faces at the gable ends
    for side in (-1, 1):
        pts = [(x, 0, Z_RIDGE), (x, side * eave, z_eave),
               (x, side * eave, z_eave - EDGE), (x, 0, Z_RIDGE - EDGE)]
        roof.face(pts if s * side < 0 else pts[::-1], "plain")
roof.finish()

# --- turn: entrance from +x to -y, as the original ----------------------------
for ob in scene.objects:
    ob.data.transform(__import__("mathutils").Matrix.Rotation(-math.pi / 2, 4, "Z"))
    ob.data.update()

# --- ambient occlusion, baked into the vertex colours ------------------------
# Corners, the porch, under the cornice and where the podium meets the ground
# get darker once and for all, the same from every view (the game's screen
# space AO only knows what is on screen). The faces are split into a fine
# grid first, so the vertices can carry the darkening.
AO_DISTANCE = 1.5    # how far around a point counts (eye heights)
AO_STRENGTH = 0.6    # 0: no darkening, 1: full

bake_ao(AO_GRID, AO_DISTANCE, AO_STRENGTH)
save(out_blend, out_glb)
