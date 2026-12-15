# BaKGL: graphics and rendering

Part of the BaKGL notes (start with `claude/bakgl-core.md`). Current state, decisions, pitfalls, open items.

## Frame and passes
- HiDPI: GUI and 3D viewport scaled by the framebuffer pixel ratio (`zoneViewportScreen`); picking uses window coordinates (`zoneViewportGL`).
- Pass chain (`graphics/postProcess.*`): scene into a multisampled image (drawn with a hidden margin, config Graphics `ViewMargin` 0.125 per side, `Camera::WidenView`; the sky, scene, god rays and AO use the widened camera, picking and cloud shadows the normal one) → resolve → god rays (radial blur from the sun, only through cloud gaps: the sky writes openness to alpha) and screen-space AO (12 samples, half resolution, only rising occluders, only on-screen samples, radius x0.25 near the camera up to full at 120 units) → composite with colour grading → window (copied, not blitted: the window is multisampled). Config Graphics: `GodRays` 3, `AmbientOcclusion` 0.8, `ColorGrading`, `Clouds`, `EnableShadows` (0 / false = off).
- The 3D view is only drawn in the main and combat views; behind menus the last picture is copied.
- Sprites: smooth outlines (4-texel blend sharpened by fwidth, alpha to coverage).
- Shaders: `#include "x.glsl"` (once each, nested, `#line` kept). Shared files: noise, cloudDome, clouds, light, heatShimmer, worldLighting, atmosphere, toneMap; `fullscreen.vert.glsl` for full screen passes (CMake list FULLSCREEN_SHADERS; new full screen shaders go there). GL helpers in `graphics/glResources.hpp` (RAII objects, MakeTexture2D, ScopedFramebuffer, ScopedCapability).
- Post effect images are sized once at start: window resize / another display's pixel ratio not handled.

## Shadows
- Hardware PCF, 12-tap rotated Poisson disk, radius 1.5 texels (up to 3x at flat light), slope-scaled bias, fade at grazing angles. Shadow box 400 units, centred 100 ahead of the camera, texel-snapped; the shadow camera starts 450 units back along the light (less cut off trees behind the party). Sprite shadows come from one fixed card per sprite (shape wrong from some sides; model trees solve it). The ground casts no shadows.
- Lighting needs the sun at least 10 degrees high (a sun stuck low caused sawtooth shadows).

## Sky, sun, moons, clouds
- Classic sky (`shaders/sky.*.glsl`, `app/celestial.hpp`, `app/frameLighting.*`): analytic Rayleigh/Mie/ozone, hue-preserving tone map, horizon pale blue; fog colour = its horizon colour.
- Realistic Sky (default; Preferences checkbox, config Game `PhysicalAtmosphere`): Hillaire 2020 (`graphics/atmosphere.*`, `shaders/atmosphere*.glsl`), tables by fragment shaders (no compute shaders on macOS): transmittance 256x64 and multi-scatter 32x32 when the air changes, sky view 192x108 per frame; camera 0.2 km up, exposure 6.1. Each world's air = Earth's scaled by its Classic values (Timirianya keeps mauve sky and red dusk). Aerial perspective in `LightSurface` (worldLighting.glsl): transmittance near the ground + horizon sky colour; config Graphics `AerialPerspective` 12 (x real air); night/underground fall back to Classic fog. Sunlight colour from `Celestial::SunTransmittance`. Physical sun disc x60, faded 40 % to warm white (Andreas: only the disc, not the sunset colours).
- Sun path like spring: rises due east, noon in the south at 90 minus tilt (Midkemia 45, Timirianya 70), sets due west. Direct light fades around sunrise/sunset; sky light never below twilight 0.22 while the sun is up; crossfade to moonlight until ~12 degrees below the horizon.
- Moons (Midkemia): Large 28 days silver 1.7 deg, Middle 19 days pale gold 1.0 deg, Small 11 days pale blue 0.5 deg; phases from the game date, visible by day (Andreas likes that). Stars rotate at 1/4 sky speed. No shadows at night.
- Timirianya (zone 9, chapter 8): mauve day sky (palette 232-238 = sky ramp), blood-red dusk glow over the whole sky, blue-white 2x sun with violet corona, orange companion star, banded gas giant low in the south, three odd moons, heat shimmer at noon, galaxy band at night.
- Clouds (`shaders/clouds.glsl`): ellipsoid dome over the zone (across = max(2.5 x half diagonal + 2000, 6000), up = 0.45 x across); horizon: three rows of side-on cumulus; overhead: billowed blobs; cover per world (Midkemia 0.4 ± 0.3, Timirianya 0.3 ± 0.2, size 1.2), drifting. Drawn into a 768² cube around the camera, one face per frame (all after a jump). Cloud shadows (512² over 10,000 units) dim direct light up to 70 %.

## Camera, culling, performance
- Scroll wheel = FOV 0.6x-1.8x (map: zoom); defaults FOV 1.8x and pitch +4 deg, saved as `FovZoom`, `CameraPitch`.
- Culling: per-object bounding radius in `RenderData` (largest radius when objects share an offset), `graphics/frustum.hpp`, tile grid `graphics/spatialGrid.hpp` (~16 objects per cell, keeps draw order; objects whose mesh changes are tested individually). Shadow pass culled to the light's box; picking draws a 33x33 px scissor square, culled to the whole view (a mouse-only frustum made clicks unreliable).
- Frame timings window (Cmd+D, `graphics/gpuTimer.hpp`). Typical GPU ~4 ms at 2560x1600 (sky 1.5, world 1.0, post 1.0). Vsync on, no extra FPS cap.
- Texture arrays reserve only the needed layers (was 20 GB RAM at start).
- 3D models are drawn relative to the camera (`ModelOverrides::MoveOrigin/RelativeTo`, double on the CPU): world coordinates of 5,000-13,000 units in float32 make depth waver by up to ~4 cm per vertex (mostly by view angle), so close surfaces flicker. Land and sprites still use world coordinates (no close layers there).

## Terrain
- Faces with blend 1 and a texture index past the texture count use their colour; palette 0xc1 picks a texture only for colour index < 8; the orange hills one2/one3 (colours 226-230) are drawn in palette greens.

## Findings
- GUI = original sprites scaled; 3D world = OpenGL; TTM scenes composed in software at 320x200.
- Coordinates: render unit = 100 game units; a tile is 640 render units; x = east, z = -game y. Near plane 1, far 4000; sky at depth 1.0.
- Midkemia lore: three moons (Large, Middle, Small), no canonical cycles; Sunset Islands in the west.
- Potential on this Mac (OpenGL 4.1, no compute shaders): stylised remaster level; next candidates: cascaded shadows, vegetation, normal maps, water, volumetric light. Optimisation ideas: instancing, GUI batching, shadow map only when needed, UBOs, mipmaps + anisotropic filtering.

## Open
- Realistic Sky: sky-coloured ambient light; clouds lit by the Classic model.
- one2/one3 hills: how does the original show them (texture pattern or plain)?
- Timirianya clouds: tune against the chapter 8 painting (Andreas to send it).
