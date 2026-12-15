# Temple model

A simple Roman podium temple that replaces the zone model `temple`.
Everything is generated: no outside images or models.

    # textures (numpy, Pillow), into a folder of your choice
    python3 make_textures.py /tmp/temple
    # model (Blender 4.x or 5.x)
    blender -b -P build_temple.py -- /tmp/temple /tmp/temple/temple.blend /tmp/temple/temple.glb
    cp /tmp/temple/temple.glb <GraphicsOverrides>/models/

Units: 1 = 100 world units = the party's eye height. Axes as in the game's
model: z up, ground at z = 0. The visible original is 13.5 wide (x -6.75 to
6.75), runs from y -13 (entrance) to 10.75 and has its ridge at 10.5; its
model also has a few points far outside the building, so its bounding box
is much larger. About 31,000 triangles (the faces are split into a 0.6 unit grid so the vertices can carry the baked ambient occlusion; settings AO_GRID, AO_DISTANCE, AO_STRENGTH in build_temple.py).
