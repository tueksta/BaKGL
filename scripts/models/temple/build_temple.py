# Builds a simple Roman podium temple for BaKGL (overrides/models/temple.glb).
# Usage: blender -b -P build_temple.py -- <texture folder> <out.blend> <out.glb>
# Units: 1 = 100 game world units = the party's eye height. Blender axes as
# in the game's model: z up, ground at z = 0. Built along x with the entrance
# at +x, then turned so that it matches the original: the long side along y,
# entrance at -y, 13.5 wide (x -6.75 to 6.75), y -13 to 10.75, ridge at 10.5.
import bpy, bmesh, math, sys
from mathutils import Vector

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
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    bsdf = m.node_tree.nodes["Principled BSDF"]
    bsdf.inputs["Base Color"].default_value = color
    bsdf.inputs["Roughness"].default_value = 0.85
    if image:
        tex = m.node_tree.nodes.new("ShaderNodeTexImage")
        tex.image = bpy.data.images.load(f"{tex_dir}/{image}")
        m.node_tree.links.new(tex.outputs["Color"], bsdf.inputs["Base Color"])
    return m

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

AO_GRID = 0.6        # (see the AO bake below) largest edge after splitting, units

# --- mesh building ---------------------------------------------------------------
class Part:
    """One object: faces with material, UVs projected in world units."""
    def __init__(self, name):
        self.name = name
        self.bm = bmesh.new()
        self.uv = self.bm.loops.layers.uv.new("UVMap")
        # 1: shaded evenly (one baked AO value per plane, see the bake)
        self.flat_ao = self.bm.faces.layers.int.new("flat_ao")
        self.mats = []
        self.vbands = {}   # material -> (z0, height): v follows z exactly
        # material -> (repeat along, repeat up (units), z of a course joint):
        # courses fitted to this part's walls instead of TILE from z = 0
        self.courses = {}

    def mat_index(self, key):
        if key not in self.mats:
            self.mats.append(key)
        return self.mats.index(key)

    def face(self, pts, mat, smooth=False, uv=None, flat_ao=False):
        verts = [self.bm.verts.new(p) for p in pts]
        f = self.bm.faces.new(verts)
        f.material_index = self.mat_index(mat)
        f.smooth = smooth
        f[self.flat_ao] = int(flat_ao)
        n = (Vector(pts[1]) - Vector(pts[0])).cross(Vector(pts[2]) - Vector(pts[0]))
        for loop, p in zip(f.loops, pts):
            loop[self.uv].uv = uv(p) if uv else self.project(p, n, mat)
        return f

    def project(self, p, n, mat):
        t, tv, z_joint = self.courses.get(mat, (TILE[mat], TILE[mat], 0.0))
        ax = max(range(3), key=lambda i: abs(n[i]))
        if ax == 2:
            return (p[0] / t, p[1] / t)
        u = p[1] if ax == 0 else p[0]
        if mat in self.vbands:
            z0, h = self.vbands[mat]
            return (u / t, (p[2] - z0) / h)
        return (u / t, (p[2] - z_joint) / tv)

    def face_towards(self, pts, normal, mat):
        """A face wound so that it faces along normal."""
        n = (Vector(pts[1]) - Vector(pts[0])).cross(Vector(pts[2]) - Vector(pts[0]))
        return self.face(pts if n.dot(Vector(normal)) >= 0 else pts[::-1], mat)

    def mitred_frame(self, x, out, corners, half_width, depth, y_end, mat):
        """A moulding along a triangle (corners: (y, z) of its centre line)
        in the plane x, sticking out by depth (direction out: +1/-1 x): one
        piece with mitred corners, the sharp base corners cut off at
        |y| = y_end."""
        def offset(d):
            # Corners of the outline moved d outwards (d < 0: inwards)
            k = len(corners)
            lines = []
            for i in range(k):
                a, b = Vector(corners[i]), Vector(corners[(i + 1) % k])
                e = (b - a).normalized()
                nrm = Vector((e.y, -e.x))
                if nrm.dot(a - sum((Vector(c) for c in corners), Vector((0, 0))) / k) < 0:
                    nrm = -nrm
                lines.append((a + nrm * d, e))
            pts = []
            for i in range(k):
                (p1, e1), (p2, e2) = lines[i - 1], lines[i]
                t = ((p2 - p1).x * e2.y - (p2 - p1).y * e2.x) / (e1.x * e2.y - e1.y * e2.x)
                pts.append(p1 + e1 * t)
            return pts
        inner = offset(-half_width)        # base left, base right, apex
        o = offset(half_width)
        def at_y(p, q, y):                 # the point of line p-q at y
            return p + (q - p) * ((y - p.x) / (q.x - p.x))
        # outer outline with the base corners cut: apex, right slope end,
        # right base end, left base end, left slope end
        ls, lb = at_y(o[2], o[0], -y_end), at_y(o[1], o[0], -y_end)
        rs, rb = at_y(o[2], o[1], y_end), at_y(o[0], o[1], y_end)
        il, ir, ia = inner
        P3 = lambda v, dx=depth: (x + out * dx, v.x, v.y)
        front = (out, 0, 0)
        for ring in ([ia, o[2], rs, ir], [ir, rs, rb], [ir, rb, lb, il],
                     [il, lb, ls], [il, ls, o[2], ia]):
            self.face_towards([P3(v) for v in ring], front, mat)
        centre = sum(inner, Vector((0, 0))) / 3
        def strips(outline, outward):
            for i in range(len(outline)):
                a, b = outline[i], outline[(i + 1) % len(outline)]
                mid = (a + b) / 2
                d = (mid - centre) * (1 if outward else -1)
                self.face_towards([P3(a, 0), P3(b, 0), P3(b), P3(a)], (0, d.x, d.y), mat)
        strips([o[2], rs, rb, lb, ls], True)
        strips([il, ir, ia], False)

    def box(self, x0, x1, y0, y1, z0, z1, mat, top=None, skip_bottom=True, bottom=None,
            skip_top=False):
        top = top or mat
        bottom = bottom or mat
        c = [(x0, y0, z0), (x1, y0, z0), (x1, y1, z0), (x0, y1, z0),
             (x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1)]
        sides = [(0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)]
        for s in sides:
            self.face([c[i] for i in s], mat)
        if not skip_top:
            self.face([c[4], c[5], c[6], c[7]], top)
        if not skip_bottom:
            self.face([c[3], c[2], c[1], c[0]], bottom)

    def frustum(self, cx, cy, z0, z1, r0, r1, mat, sides=24, cap=True):
        ring = lambda z, r: [(cx + r * math.cos(2 * math.pi * i / sides),
                              cy + r * math.sin(2 * math.pi * i / sides), z)
                             for i in range(sides)]
        a, b = ring(z0, r0), ring(z1, r1)
        circ = 2 * math.pi * r0
        for i in range(sides):
            j = (i + 1) % sides
            u0, u1 = i / sides * circ / TILE[mat], (i + 1) / sides * circ / TILE[mat]
            pts = [a[i], a[j], b[j], b[i]]
            uvs = {0: (u0, z0 / TILE[mat]), 1: (u1, z0 / TILE[mat]),
                   2: (u1, z1 / TILE[mat]), 3: (u0, z1 / TILE[mat])}
            k = iter(range(4))
            self.face(pts, mat, smooth=True, uv=lambda p, k=k, uvs=uvs: uvs[next(k)])
        if cap:
            self.face(b, mat)

    def bevel_box(self, x0, x1, y0, y1, z0, z1, mat, bevel, skip_top=False):
        """A box with chamfered edges (all twelve edges). skip_top: without the
        flat top (hidden under something resting on it, which would fight
        with it for the same depth)."""
        tmp = bmesh.new()
        bmesh.ops.create_cube(tmp, size=1.0)
        for v in tmp.verts:
            v.co = Vector((x0 if v.co.x < 0 else x1, y0 if v.co.y < 0 else y1,
                           z0 if v.co.z < 0 else z1))
        bmesh.ops.bevel(tmp, geom=list(tmp.edges), offset=bevel, segments=1,
                        affect="EDGES", profile=0.5)
        bmesh.ops.recalc_face_normals(tmp, faces=tmp.faces)
        for f in tmp.faces:
            if skip_top and f.normal.z > 0.99 and all(abs(v.co.z - z1) < 1e-6 for v in f.verts):
                continue
            self.face([tuple(v.co) for v in f.verts], mat)
        tmp.free()

    def finish(self):
        me = bpy.data.meshes.new(self.name)
        self.bm.to_mesh(me)
        self.bm.free()
        for key in self.mats:
            me.materials.append(MAT[key])
        ob = bpy.data.objects.new(self.name, me)
        scene.collection.objects.link(ob)
        return ob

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

def split_long_edges(ob):
    bm = bmesh.new()
    bm.from_mesh(ob.data)
    for _ in range(8):
        long_edges = [e for e in bm.edges if e.calc_length() > AO_GRID * 1.5]
        if not long_edges:
            break
        bmesh.ops.subdivide_edges(bm, edges=long_edges, cuts=1, use_grid_fill=True)
    bmesh.ops.triangulate(bm, faces=[f for f in bm.faces if len(f.verts) > 4])
    bm.to_mesh(ob.data)
    bm.free()

meshes = [ob for ob in scene.objects if ob.type == "MESH"]
for ob in meshes:
    split_long_edges(ob)
    # Float: stored linear, exported as is (byte colours are sRGB and
    # would come out darker)
    ob.data.color_attributes.new("AO", "FLOAT_COLOR", "CORNER")
    ob.data.color_attributes.active_color_name = "AO"

# The ground around the temple occludes too, but is not exported
bpy.ops.mesh.primitive_plane_add(size=200, location=(0, 0, 0))
ground = bpy.context.object

scene.render.engine = "CYCLES"
scene.cycles.device = "CPU"
scene.cycles.samples = 128   # less noise from corner point to corner point
if scene.world is None:
    scene.world = bpy.data.worlds.new("World")
scene.world.light_settings.distance = AO_DISTANCE
bpy.ops.object.select_all(action="DESELECT")
for ob in meshes:
    ob.select_set(True)
bpy.context.view_layer.objects.active = meshes[0]
bpy.ops.object.bake(type="AO", target="VERTEX_COLORS")
bpy.data.objects.remove(ground)

for ob in meshes:
    attr = ob.data.color_attributes["AO"]
    # Faces marked flat_ao: the mean of each plane (by facing) for all of them
    flat = ob.data.attributes.get("flat_ao")
    if flat is not None:
        planes = {}
        for poly in ob.data.polygons:
            if flat.data[poly.index].value:
                key = tuple(round(c) for c in poly.normal)
                planes.setdefault(key, []).extend(poly.loop_indices)
        for loops in planes.values():
            mean = sum(attr.data[i].color[0] for i in loops) / len(loops)
            for i in loops:
                attr.data[i].color = (mean, mean, mean, 1.0)
    for c in attr.data:
        ao = c.color[0]
        v = 1.0 - AO_STRENGTH * (1.0 - ao)
        c.color = (v, v, v, 1.0)

# --- check and save ----------------------------------------------------------------
lo = Vector((1e9,) * 3); hi = Vector((-1e9,) * 3); tris = 0
for ob in scene.objects:
    for v in ob.data.vertices:
        lo = Vector(map(min, lo, v.co)); hi = Vector(map(max, hi, v.co))
    ob.data.calc_loop_triangles(); tris += len(ob.data.loop_triangles)
print("bounds", tuple(round(c, 2) for c in lo), tuple(round(c, 2) for c in hi), "triangles", tris)

for img in bpy.data.images:
    img.pack()
bpy.ops.wm.save_as_mainfile(filepath=out_blend)
bpy.ops.export_scene.gltf(filepath=out_glb, export_format="GLB", export_yup=True,
                          export_image_format="JPEG", export_apply=True,
                          export_vertex_color="ACTIVE")
print("saved")
