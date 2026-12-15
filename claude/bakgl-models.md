# BaKGL: 3D models

Part of the BaKGL notes (start with `claude/bakgl-core.md`). Current state, decisions, pitfalls, open items.

## How overrides work
- `<overrides>/models/<name>.glb` replaces a world sprite (name from `list_sprites`, "a" variant fallback; position and scale from the sprite, hashed yaw) or a zone 3D model (`display_tbl` names; keeps the original's place and turn). Picking and collision still use the original.
- Loader `graphics/model3d.*` (cgltf): node transforms, normals, UVs, vertex colours (COLOR_0, used for baked AO), base colour texture (each image loaded once per model), alpha mask, double sided. `graphics/modelOverrides.*`: instances per pass, drawn at the end of each scene pass and in the shadow pass, relative to the camera. Snow on upward faces in zone 6.
- Units and axes: 1 world unit = 100 game units = the party's eye height (~1.7 m). Blender axes as the game's model (x, y; z up), origin at the original's origin, ground at z = 0; the glTF exporter's y-up conversion matches. A zone model's points are drawn at point x 2^scale / 100.
- Direction: Andreas makes models in Blender, or Claude builds them by script (bpy).

## Rules for models (pitfalls)
- Size a replacement from the points the faces use (`display_tbl Z01.TBL <model>`), never the bounding box: zone models contain stray points far outside (temple: ±12000).
- No coplanar overlapping faces; nothing layered closer than a few cm (check `scripts/models/find_coplanar_faces.py`; its bounding boxes give false hits on triangles).
- Vertex-baked AO needs evenly spaced vertices: split faces to a grid; big triangles give stripes (build them in strips, or shade them evenly).
- Parts under a roof must follow the roof's slope with clearance (`scripts/models/temple/check_under_roof.py`).
- Check with close-up renders before sending; batch fixes into one build.
- Andreas replaces the file himself (`cp ~/Downloads/<name>.glb ~/BaKGL/data/overrides/models/`); the download may get a " 2" suffix.

## Temple (zone model `temple`, #126 in zones 1-5, #124 in zone 6)
- Original building: x ±6.75, y -13 (entrance) to 10.75, ridge 10.5 (world units).
- Replacement: Roman podium temple, built by `scripts/models/temple/` (`make_textures.py` → stone with joints, plain stone, column stone, roof tiles, entablature band, weathered gold; `build_temple.py` → `temple.glb` + `temple.blend`, Cycles AO bake into vertex colours). Entrance at -y; podium with 4 steps and pedestals; 4 x 6 columns (side and back columns centred on the hall walls) with base mouldings, neck rings (upper one gilded), capitals, plain abacus; door frame and pediment mouldings; ~30,000 triangles, 6 textures, 3.6 MB.
- Andreas' choices: walls and floor with block joints, details and undersides plain; stairs with joints, one course per step, joints along the step; podium walls one course to the cornice, no joint at the ground; pediment triangle plain, mitred moulding; gold only on the top neck ring.

## Open
- Tree models (Blender) by Andreas; maybe billboards for distant trees.
