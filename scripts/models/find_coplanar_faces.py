# Usage: blender -b -P find_coplanar_faces.py -- <file.blend>
# (bounding boxes per face: triangles can give false hits)
# Lists faces that lie in the same plane and overlap (z-fighting)
import bpy, sys, bmesh
from mathutils import Vector
from collections import defaultdict
bpy.ops.wm.open_mainfile(filepath=sys.argv[-1])
planes = defaultdict(list)
for ob in bpy.data.objects:
    if ob.type != 'MESH': continue
    me = ob.data
    for p in me.polygons:
        n = p.normal
        ax = max(range(3), key=lambda i: abs(n[i]))
        if abs(n[ax]) < 0.999: continue          # only axis-aligned faces
        co = [me.vertices[v].co for v in p.vertices]
        d = round(co[0][ax], 3)
        others = [i for i in range(3) if i != ax]
        lo = [min(c[i] for c in co) for i in others]
        hi = [max(c[i] for c in co) for i in others]
        planes[(ax, d)].append((ob.name, p.index, lo, hi, n[ax] > 0, me.materials[p.material_index].name))
found = defaultdict(float)
for key, faces in planes.items():
    # merge by object+material to reduce noise: check overlaps between different source boxes
    for i in range(len(faces)):
        for j in range(i + 1, len(faces)):
            a, b = faces[i], faces[j]
            w = min(a[3][0], b[3][0]) - max(a[2][0], b[2][0])
            h = min(a[3][1], b[3][1]) - max(a[2][1], b[2][1])
            if w > 1e-3 and h > 1e-3 and a[4] == b[4]:
                found[(key, a[0], a[5], b[0], b[5])] += w * h
for k, area in sorted(found.items(), key=lambda kv: -kv[1])[:25]:
    print(k, round(area, 3))
print('total', len(found))
