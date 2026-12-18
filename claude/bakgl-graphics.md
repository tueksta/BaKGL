# BaKGL: graphics and rendering

Part of the BaKGL notes (start with `claude/bakgl-core.md`). Current state, decisions, pitfalls, open items.

## Rule: the world's 0 point is irrelevant
Never compute patterns, waves, noise, rotations or precision-sensitive values from absolute world coordinates unless something explicitly depends on the origin (it caused depth flicker and moiré swirls). Work relative to the camera, a local point (a model's own space, a grid's corner), or advect (flow maps).

## Frame and passes
- HiDPI: GUI and 3D viewport scaled by the framebuffer pixel ratio (`zoneViewportScreen`); picking uses window coordinates (`zoneViewportGL`).
- Pass chain (`graphics/postProcess.*`): scene into a multisampled image with a hidden margin (Graphics `ViewMargin` 0.125 per side, `Camera::WidenView`; sky, scene, god rays, AO use the widened camera, picking and cloud shadows the normal one) → resolve → god rays (from the sun through cloud gaps: the sky writes openness to alpha) and AO at half resolution → composite with grading → window (copied, not blitted). Config Graphics: `GodRays` 3, `AmbientOcclusion` 0.8, `ColorGrading`, `Clouds`, `EnableShadows`.
- Scene image 2 = smooth normal in camera space (`sceneNormal.glsl`): every shader drawing into the scene writes it at the start of main (`WriteSceneNormal` for land/models, `WriteNoSceneNormal` for sprites, water, sky, 3D text; alpha 1 so blending replaces). A new scene shader must include it too.
- AO: 12 samples, only steeply rising occluders (`smoothstep(0.3, 0.75, rise)`), only on-screen samples, radius x0.25 near the camera up to full at 120 units; surface direction from scene image 2, else from depth (depth normals are per triangle: every fold showed as a line).
- The 3D view is only drawn in the main and combat views; behind menus the last picture is copied. Post images are sized once at start (window resize not handled).
- Shaders: `#include "x.glsl"` (once each, nested, `#line` kept); new shared files are globbed by CMake (reconfigure, then rebuild ADLMIDI). `fullscreen.vert.glsl` for full screen passes (list FULLSCREEN_SHADERS). GL helpers in `graphics/glResources.hpp`.
- Mac drivers (AMD): drawing with no vertex data draws nothing; always bind vertex data at attribute 0. Huge primitives: work out distance/eye direction per pixel.
- Sprites: smooth outlines (fwidth, alpha to coverage). GUI sprite sheets pad each layer by 1 transparent texel.

## Hills, mountains and waterfalls (`graphics/terrainDetail.*`, config Graphics `DetailedTerrain`, default on)
- `BAK::IsHill`: HILL or LANDSCAPE, not a sprite (waterfalls fall*/spring* included). `ZoneItemToMeshObject` calls `Graphics::DetailHill(mesh, scale, keptLayers)` with river, waterfall and bank layers kept. Models under 1 m high stay as they are.
- Steps: cut on a grid (cell = size/40, 3-12 m) → `RoundHill` → `SmoothNearWater` → noise along the normal (up to min(0.1 H, 8 m), raised x0.4, none at the foot/outline/water) → normals from an xz grid (`GridNormals`, robust to the original's T joints) → one tint per hill, terrain material marker (blend -1, texture coords = point in the model in metres).
- `RoundHill`: height field of the hill (highest face above each grid point), Taubin blur (radius = width/4), stretched back to full height. Outside the outline the edge height is carried outwards (ranges are several models meeting at a cut ridge: no notches); corners on the outline stay where the original has them, fully rounded 3 cells in (folds at range seams accepted for now). Kept faces are fixed at their own height in the field (rock rounds down to the water, not over it); rock touching them stays put.
- `SmoothNearWater`: the rock within 5 cells of a kept face's rim is smoothed in 3D (average of rock within 2.5 cells, 8 rounds; rim, outline and foot fixed), because a height field cannot hold upright cliffs.
- Shader (`terrain.glsl`, used in `directional.frag.glsl`): triplanar patches (30 m) and detail (2.5 m), rock where steep, bumps, fades by 260 m. Projections in the model's directions (normal turned back by `transpose(mat3(M))`; turned models had stripes).
- Cost: zone 1 has 528 hill instances of 12 models; detail per model about 0.8 s at load (all shared meshes 7 MB). Per-instance meshes would be 316 MB / 30+ s: not an option.
- Tools (sandbox): `/tmp/bridgecheck/hill <TBL> <model> [ice]` writes /tmp/hill0.bin and /tmp/hill.bin, `/tmp/hillprev/p.py out.png eye target` renders them; `aotest.py` runs the real AO shader on them; `count <TBL> <WLD...>` counts hill instances and groups. Lost on reset.

## Roads and ground tiles (`bak/worldFactory.cpp`)
- Normals by Newell's method (`FaceNormal`; collinear first corners gave NaN, dark tiles and a sky hole).
- Road and path faces of t-tiles (colour 1 road, 2 path; 3 river) lifted 0.02 straight up (g-tiles and t-tiles are coplanar: z-fighting).
- Road texture along the face's longest edge, once across its width (`RoadFrame`).
- Overlapping road faces (`UncoverFaces`/`SubtractConvex`): the one with more corners inside the other (the incoming street of a T) is cut; on a tie the smaller.
- Palette notes: blend 1 with a texture index past the count uses its colour; palette 0xc1 picks a texture only for colour < 8; one2/one3 hills (colours 226-230) in palette greens.

## Water
- Water field (`game/waterSurvey.*`, ~4 m texels, unit 3): R depth to a real shore, G sea (255 = open sea surface), BA flow (to the sea; without sea away from/towards waterfalls). Foam map (unit 8). F7 debug view.
- Open sea only in Z02 (coast) and Z09 (Timirianya) (`FinishWater`); elsewhere rivers run off the map and the sea flooded the land. Edge water must be at least 100 m long (`sMinCoast`). `ocean.*.glsl` draws a grid around the camera, ~12 m under land.
- Moving water: water faces cut on a 4 m grid (`SplitOnGrid`), waves in the vertex shader (sea swell 4 trains up to 0.3 m, rivers flow noise up to 15 cm, still at the shore); config Game `AnimatedWater`.
- Waterfalls: steep water faces get streaks at 7 m/s, foam at their feet, surf at sea shores.
- Look (`water.glsl`): sea deep blue to green-blue, rivers keep their texture colour, lighter shallows, sun glint (leave it). Cost: world pass 5.7 → 2.7 ms.
- Ideas: Fresnel sky reflection, seen bottom, planar reflections.

## Shadows
- Hardware PCF, 12-tap Poisson disk, slope-scaled bias. Shadow box 400 units, 100 ahead of the camera, texel-snapped, camera 450 back along the light. Sprite shadows from one fixed card. The ground casts none. Lighting needs the sun at least 10 degrees high.

## Sky, sun, moons, clouds
- Classic sky (`sky.*.glsl`, `app/celestial.hpp`, `app/frameLighting.*`): analytic, hue-preserving tone map; fog = horizon colour.
- Realistic Sky (default; `PhysicalAtmosphere`): Hillaire 2020 (`graphics/atmosphere.*`), tables by fragment shaders; each world's air scaled by its Classic values; aerial perspective in `LightSurface` (`AerialPerspective` 12). Sun disc x60, 40 % to warm white.
- Sun: rises east, noon south at 90 minus tilt (Midkemia 45, Timirianya 70). Moons: Large 28 d silver, Middle 19 d gold, Small 11 d blue; visible by day. Stars at 1/4 sky speed.
- Timirianya (zone 9): mauve sky, red dusk, blue-white 2x sun, orange companion, gas giant, three moons, heat shimmer, galaxy band.
- Clouds (`clouds.glsl`): ellipsoid dome, horizon cumulus rows, overhead blobs, cover per world, drifting; 768² cube, one face per frame; cloud shadows dim direct light up to 70 %.

## Camera, culling, performance
- Scroll = FOV 0.6x-1.8x; defaults FOV 1.8x, pitch +4 deg (`FovZoom`, `CameraPitch`).
- Culling: per-object radius, `graphics/frustum.hpp`, tile grid `graphics/spatialGrid.hpp`. Shadow pass culled to the light's box; picking a 33x33 px scissor square.
- Frame timings (Cmd+D, `graphics/gpuTimer.hpp`): GPU ~4 ms at 2560x1600. World pass under 5 ms is acceptable (Andreas).
- 3D models drawn relative to the camera (double on the CPU); land and sprites still in world coordinates (a relative-land patch is stashed in the sandbox, unsent).
- `Camera::GetPosition` = game units; render units = `GetNormalisedPosition`. Near plane 1 render unit (~140 game units at the view's corners).

## Findings
- Coordinates: render unit = 100 game units = 1 m; tile 640 render units; x east, z = -game y; far 4000.
- Water data: all water flat at 0 except waterfall models (fall1 up to 3000); sea = g0 tiles or river model faces; rivers r0 models on the ground.
- Waterfall models: colour 3 river, 5 bank, 6 falling water (any palette).
- This Mac: OpenGL 4.1, no compute shaders. Next candidates: cascaded shadows, vegetation, normal maps.

## Open
- Hills: seams of ranges keep a fold (fix: one height map for the whole zone, sampled in the vertex shaders, about 14 MB for zone 1, not built); hills reaching beyond their straight-edged outline.
- Several waterfalls on one river (Z07): part flows upstream (fine for now).
- Realistic Sky: sky-coloured ambient; clouds lit by the Classic model. Timirianya clouds vs the chapter 8 painting.
