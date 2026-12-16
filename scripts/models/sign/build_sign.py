# Builds the town marker stone for BaKGL (overrides/models/sign<N>.glb).
# Usage: blender -b -P build_sign.py -- <texture folder> <out.blend> <out.glb>
# A square pillar on a low slab, a recessed neck, a head block and a pointed
# cap, like the sprite (without its bush). The game scales a model that
# replaces a sprite to the sprite's height, so only the proportions count;
# built 1.5 units tall, about a third as wide. The same carving on all four sides: the stone's
# turn in the game is not known, and one model serves every town.
import bpy, os, sys
from mathutils import Vector
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common"))
import blendkit
from blendkit import bake_ao, save

tex_dir, out_blend, out_glb = sys.argv[-3], sys.argv[-2], sys.argv[-1]
bpy.ops.wm.read_factory_settings(use_empty=True)

# --- dimensions (units; ground at z = 0) ----------------------------------------
BASE_W, BASE_TOP = 0.58, 0.08
BODY_W0, BODY_W1, BODY_TOP = 0.52, 0.46, 0.92    # body: carved sides
NECK_W, NECK_TOP = 0.32, 0.98
HEAD_W, HEAD_TOP = 0.37, 1.24
CAP_W, CAP_TOP = 0.39, 1.50
# (make_textures.py draws the carving for a side of FACE_W x FACE_H =
# 0.49 x 0.84, the body's mean width and height, and samples the stone at
# STONE_TILE units per repeat)
STONE_TILE = 1.5

MAT = {
    "stone": blendkit.material("Stone", f"{tex_dir}/sign_stone.jpg"),
    "carved": blendkit.material("Carved side", f"{tex_dir}/sign_face.jpg"),
}
Part = blendkit.parts(MAT, {"stone": STONE_TILE, "carved": STONE_TILE})


def carved(z0, z1):
    """The carving texture across a whole side, upright as seen from outside."""
    def side(pts, n):
        right = Vector((0, 0, 1)).cross(n).normalized()
        ts = [Vector(p).dot(right) for p in pts]
        zs = [p[2] for p in pts]
        def uv(p):
            # u from the side's left to right edge at this height (the side
            # tapers), v from the bottom of the body to its top
            z = p[2]
            at = [t for t, pz in zip(ts, zs) if abs(pz - z) < 1e-6]
            lo, hi = (min(at), max(at)) if len(at) > 1 else (min(ts), max(ts))
            t = Vector(p).dot(right)
            return ((t - lo) / (hi - lo) if hi > lo else 0.5, (z - z0) / (z1 - z0))
        return "carved", uv
    return side


def square(part, w, z0, z1, bevel, top_inset=0.0, side=None, skip_top=False):
    h = w / 2
    part.bevel_box(-h, h, -h, h, z0, z1, "stone", bevel, skip_top=skip_top,
                   top_inset=top_inset, side=side)


stone = Part("Stone")
square(stone, BASE_W, 0.0, BASE_TOP, 0.02)
square(stone, BODY_W0, BASE_TOP, BODY_TOP, 0.025, top_inset=(BODY_W0 - BODY_W1) / 2,
       side=carved(BASE_TOP, BODY_TOP))
square(stone, NECK_W, BODY_TOP, NECK_TOP, 0.004)
square(stone, HEAD_W, NECK_TOP, HEAD_TOP, 0.008)
square(stone, CAP_W, HEAD_TOP, CAP_TOP, 0.004, top_inset=CAP_W / 2 - 0.006)   # pointed cap
stone.finish()

bake_ao(grid=0.08, distance=0.3, strength=0.6)
save(out_blend, out_glb)
