# Shared helpers for model scripts run in Blender (bpy): materials, mesh
# building (Part), AO baked into vertex colours, checks and glTF export.
import bpy, bmesh, math
from mathutils import Vector


def material(name, image_path=None, color=(1, 1, 1, 1)):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    bsdf = m.node_tree.nodes["Principled BSDF"]
    bsdf.inputs["Base Color"].default_value = color
    bsdf.inputs["Roughness"].default_value = 0.85
    if image_path:
        tex = m.node_tree.nodes.new("ShaderNodeTexImage")
        tex.image = bpy.data.images.load(image_path)
        m.node_tree.links.new(tex.outputs["Color"], bsdf.inputs["Base Color"])
    return m


def parts(materials, tile):
    """A Part class using these materials and texture repeats."""
    return type("Part", (Part,), {"materials": materials, "tile": tile})


class Part:
    """One object: faces with material, UVs projected in world units.
    Subclass with materials (key -> material) and tile (key -> units per
    texture repeat), see parts()."""
    materials = {}
    tile = {}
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
        t, tv, z_joint = self.courses.get(mat, (self.tile[mat], self.tile[mat], 0.0))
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
            u0, u1 = i / sides * circ / self.tile[mat], (i + 1) / sides * circ / self.tile[mat]
            pts = [a[i], a[j], b[j], b[i]]
            uvs = {0: (u0, z0 / self.tile[mat]), 1: (u1, z0 / self.tile[mat]),
                   2: (u1, z1 / self.tile[mat]), 3: (u0, z1 / self.tile[mat])}
            k = iter(range(4))
            self.face(pts, mat, smooth=True, uv=lambda p, k=k, uvs=uvs: uvs[next(k)])
        if cap:
            self.face(b, mat)

    def bevel_box(self, x0, x1, y0, y1, z0, z1, mat, bevel, skip_top=False,
                  top_inset=0.0, side=None):
        """A box with chamfered edges (all twelve edges). skip_top: without the
        flat top (hidden under something resting on it, which would fight
        with it for the same depth). top_inset: the top is smaller by this on
        every side (a tapering block). side(pts, normal): for the four big
        side faces, returns (material, uv function) or None for the usual."""
        tmp = bmesh.new()
        bmesh.ops.create_cube(tmp, size=1.0)
        for v in tmp.verts:
            d = top_inset if v.co.z > 0 else 0.0
            v.co = Vector((x0 + d if v.co.x < 0 else x1 - d, y0 + d if v.co.y < 0 else y1 - d,
                           z0 if v.co.z < 0 else z1))
        bmesh.ops.bevel(tmp, geom=list(tmp.edges), offset=bevel, segments=1,
                        affect="EDGES", profile=0.5)
        bmesh.ops.recalc_face_normals(tmp, faces=tmp.faces)
        for f in tmp.faces:
            if skip_top and f.normal.z > 0.99 and all(abs(v.co.z - z1) < 1e-6 for v in f.verts):
                continue
            pts = [tuple(v.co) for v in f.verts]
            custom = None
            if side and abs(f.normal.z) < 0.5 and max(abs(f.normal.x), abs(f.normal.y)) > 0.9:
                custom = side(pts, f.normal.copy())
            if custom:
                self.face(pts, custom[0], uv=custom[1])
            else:
                self.face(pts, mat)
        tmp.free()

    def finish(self):
        me = bpy.data.meshes.new(self.name)
        self.bm.to_mesh(me)
        self.bm.free()
        for key in self.mats:
            me.materials.append(self.materials[key])
        ob = bpy.data.objects.new(self.name, me)
        bpy.context.scene.collection.objects.link(ob)
        return ob


# --- ambient occlusion, baked into the vertex colours ------------------------
# Corners and contact areas get darker once and for all, the same from every
# view (the game's screen space AO only knows what is on screen). Faces are
# split into a grid first so the vertices can carry the darkening; faces
# marked flat_ao get one value per plane (big faces near a fast-changing
# shadow would show stripes).
def split_long_edges(ob, grid):
    bm = bmesh.new()
    bm.from_mesh(ob.data)
    for _ in range(8):
        long_edges = [e for e in bm.edges if e.calc_length() > grid * 1.5]
        if not long_edges:
            break
        bmesh.ops.subdivide_edges(bm, edges=long_edges, cuts=1, use_grid_fill=True)
    bmesh.ops.triangulate(bm, faces=[f for f in bm.faces if len(f.verts) > 4])
    bm.to_mesh(ob.data)
    bm.free()


def bake_ao(grid, distance, strength, samples=128, ground_size=200):
    """grid: largest edge after splitting; distance: how far around a point
    counts; strength: 0 no darkening, 1 full. The ground plane occludes too
    but is not kept."""
    scene = bpy.context.scene
    meshes = [ob for ob in scene.objects if ob.type == "MESH"]
    for ob in meshes:
        split_long_edges(ob, grid)
        # Float: stored linear, exported as is (byte colours are sRGB and
        # would come out darker)
        ob.data.color_attributes.new("AO", "FLOAT_COLOR", "CORNER")
        ob.data.color_attributes.active_color_name = "AO"

    bpy.ops.mesh.primitive_plane_add(size=ground_size, location=(0, 0, 0))
    ground = bpy.context.object

    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = samples
    if scene.world is None:
        scene.world = bpy.data.worlds.new("World")
    scene.world.light_settings.distance = distance
    bpy.ops.object.select_all(action="DESELECT")
    for ob in meshes:
        ob.select_set(True)
    bpy.context.view_layer.objects.active = meshes[0]
    bpy.ops.object.bake(type="AO", target="VERTEX_COLORS")
    bpy.data.objects.remove(ground)

    for ob in meshes:
        attr = ob.data.color_attributes["AO"]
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
            v = 1.0 - strength * (1.0 - c.color[0])
            c.color = (v, v, v, 1.0)


def save(out_blend, out_glb):
    """Prints bounds and triangle count, saves the .blend (images packed)
    and exports the .glb (y up, JPEG images, vertex colours)."""
    scene = bpy.context.scene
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
