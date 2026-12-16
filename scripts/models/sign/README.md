# Town marker stone

Replaces the town marker sprites (`sign2`, `sign3`, ... in `list_sprites`;
they all show the same stone). Everything is generated: no outside images.

    python3 make_textures.py /tmp/sign
    blender -b -P build_sign.py -- /tmp/sign /tmp/sign/sign.blend /tmp/sign/sign.glb
    # one file per sprite name, e.g.
    cp /tmp/sign/sign.glb <GraphicsOverrides>/models/sign2.glb

The game scales a model that replaces a sprite to the sprite's height, so
only the proportions matter. The carving (the old map sign for a town, a
ring with a crossroads, over a band of invented runes) is on all four sides.
Shared helpers: `../common/blendkit.py` (Blender), `../common/texgen.py`
(textures).
