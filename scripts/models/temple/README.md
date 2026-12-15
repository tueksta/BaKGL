# Temple model

A simple Roman podium temple that replaces the zone model `temple`.
Everything is generated: no outside images or models.

    # textures (numpy, Pillow), into a folder of your choice
    python3 make_textures.py /tmp/temple
    # model (Blender 4.x or 5.x)
    blender -b -P build_temple.py -- /tmp/temple /tmp/temple/temple.blend /tmp/temple/temple.glb
    cp /tmp/temple/temple.glb <GraphicsOverrides>/models/

Units: 1 = 100 world units = the party's eye height. Axes as in Blender:
x along the building (entrance at +x), y across, z up, ground at z = 0.
The original is 240 x 80 with its top at 74.6 and its foundation down to
-20.48; this model keeps those bounds. About 5,000 triangles.
