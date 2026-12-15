# Usage: blender -b -P check_under_roof.py -- temple.blend
# Prints the highest point of the other parts above the roof's tiled surface
# (must be negative: else it pokes through the roof)
import bpy, sys
bpy.ops.wm.open_mainfile(filepath=sys.argv[-1])
# after the turn: entrance at -y, the ridge along y, roof slopes in x
roof = bpy.data.objects["Roof"].data
zr = max(v.co.z for v in roof.vertices)
xe = max(abs(v.co.x) for v in roof.vertices); ze = max(v.co.z for v in roof.vertices if abs(abs(v.co.x) - xe) < 1e-4)  # the tiles at the eave
ys = [v.co.y for v in roof.vertices]; y0, y1 = min(ys), max(ys)
worst = -9
for name in ("Entablature", "Columns", "Cella", "Podium"):
    for v in bpy.data.objects[name].data.vertices:
        if y0 <= v.co.y <= y1 and abs(v.co.x) <= xe:
            roof_z = zr - (zr - ze) * abs(v.co.x) / xe
            if v.co.z - roof_z > worst: worst, where = v.co.z - roof_z, (name, tuple(round(c, 2) for c in v.co))
print("highest point above the roof surface: %.3f" % worst, where)
