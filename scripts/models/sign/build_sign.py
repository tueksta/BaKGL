# Builds the town marker stone for BaKGL (overrides/models/sign<N>.glb).
# Usage: blender -b -P build_sign.py -- <texture folder> <out.blend> <out.glb>
# Two fieldstones, roughly squared and set on each other like the sprite
# (without its bush): a big lower block with the carving on its sides and a
# low cap stone running to a blunt point, a little off centre and tilted.
# Each stone: a box with rounded edges, split finely, then bent by large
# noise (its outline) and small noise (its surface). The game scales a model
# that replaces a sprite to the sprite's height, so only the proportions
# count; built 1.5 units tall. The same carving on all four sides: the
# stone's turn in the game is not known, and one model serves every town.
import bpy, bmesh, math, os, sys
from mathutils import Matrix, Vector, noise
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common"))
import blendkit
from blendkit import bake_ao, save

tex_dir, out_blend, out_glb = sys.argv[-3], sys.argv[-2], sys.argv[-1]
bpy.ops.wm.read_factory_settings(use_empty=True)

# --- dimensions (units; ground at z = 0) ----------------------------------------
LOW_W0, LOW_W1, LOW_TOP = 0.56, 0.46, 1.20     # lower stone: bottom and top width
UP_W, UP_TOP, UP_SINK = 0.40, 1.50, 0.03       # upper stone, sunk a little into the lower
# (make_textures.py draws the carving for a side of FACE_W x FACE_H, the
# lower stone's mean width and height, and samples the stone at STONE_TILE
# units per repeat)
FACE_W, FACE_H = (LOW_W0 + LOW_W1) / 2, LOW_TOP
STONE_TILE = 1.5
GRID = 0.035                                   # mesh fineness for the bending

MAT = {
    "stone": blendkit.material("Stone", f"{tex_dir}/sign_stone.jpg"),
    "carved": blendkit.material("Carved side", f"{tex_dir}/sign_face.jpg"),
}


def rough_stone(name, w0, w1, z0, z1, round_by, point=0.0, carved=False,
                big=0.05, small=0.008, seed=0, tilt=(0, 0), shift=(0, 0)):
    """A fieldstone: a box (bottom w0 wide, top w1, with the top drawn in to
    `point` of its width for a blunt tip), edges rounded by `round_by`,
    bent by noise: `big` (outline) and `small` (surface), in units."""
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    for v in bm.verts:
        top = v.co.z > 0
        w = (w1 * (point if point else 1.0)) if top else w0
        v.co = Vector((v.co.x * w, v.co.y * w, z1 if top else z0))
    bmesh.ops.bevel(bm, geom=list(bm.edges), offset=round_by, segments=3,
                    affect="EDGES", profile=0.5)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    uv = bm.loops.layers.uv.new("UVMap")
    mats = {"stone": 0, "carved": 1}
    # UVs before bending: the stone texture projected in units; the carving
    # stretched over each whole side of the lower stone
    for f in bm.faces:
        n = f.normal
        side = max(abs(n.x), abs(n.y)) > 0.75 and abs(n.z) < 0.5
        use = "carved" if carved and side else "stone"
        f.material_index = mats[use]
        ax = max(range(3), key=lambda i: abs(n[i]))
        for loop in f.loops:
            p = loop.vert.co
            if use == "carved":
                right = Vector((0, 0, 1)).cross(Vector((round(n.x), round(n.y), 0))).normalized()
                half = (w0 + (w1 - w0) * (p.z - z0) / (z1 - z0)) / 2
                loop[uv].uv = ((p.dot(right) + half) / (2 * half), (p.z - z0) / (z1 - z0))
            elif ax == 2:
                loop[uv].uv = (p.x / STONE_TILE, p.y / STONE_TILE)
            else:
                loop[uv].uv = ((p.y if ax == 0 else p.x) / STONE_TILE, p.z / STONE_TILE)
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    for key in mats:
        me.materials.append(MAT[key])
    ob = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(ob)
    blendkit.split_long_edges(ob, GRID)
    # Bend: large noise for an irregular outline, small for the surface; the
    # bottom of the lower stone stays on the ground
    offset = Vector((seed * 7.1, seed * 3.7, seed * 5.3))
    for v in me.vertices:
        p = v.co.copy()
        d = noise.noise_vector(p / 0.35 + offset) * big + noise.noise_vector(p / 0.06 + offset) * small
        if z0 <= 0.0:
            d.z *= min(1.0, p.z / 0.1)
        v.co = p + d
    me.transform(Matrix.Translation((shift[0], shift[1], 0))
                 @ Matrix.Translation((0, 0, z0)) @ Matrix.Rotation(tilt[0], 4, "X")
                 @ Matrix.Rotation(tilt[1], 4, "Y") @ Matrix.Translation((0, 0, -z0)))
    # Smooth shading; sharp only where the stone really has an edge
    bm = bmesh.new()
    bm.from_mesh(me)
    for e in bm.edges:
        e.smooth = not (e.is_manifold and e.calc_face_angle(0) > 0.6)
    for f in bm.faces:
        f.smooth = True
    bm.to_mesh(me)
    bm.free()
    return ob


rough_stone("Lower stone", LOW_W0, LOW_W1, 0.0, LOW_TOP, round_by=0.07,
            carved=True, big=0.02, small=0.003, seed=1)
rough_stone("Upper stone", UP_W, UP_W * 0.85, LOW_TOP - UP_SINK, UP_TOP, round_by=0.05,
            point=0.55, big=0.02, small=0.004, seed=2,
            tilt=(math.radians(4), math.radians(-3)), shift=(0.015, -0.01))

bake_ao(grid=GRID * 2, distance=0.3, strength=0.7, samples=1024)
save(out_blend, out_glb)
