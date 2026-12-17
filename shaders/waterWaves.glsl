// The water field and the waves on the water, shared by the vertex shaders
// (which move the surface) and the fragment shaders (which light it).
// Field (Game::WaterSurvey::Field): R depth (1 = 64 m or more from the
// shore), G sea (255 exactly: the open sea surface is drawn there), BA flow
// towards the sea, 0.5 = none

#include "time.glsl"

uniform sampler2D waterField;
uniform sampler2D waterFoam;    // R: foam where waterfalls come down
uniform vec2 waterFieldOrigin;  // game units
uniform vec2 waterFieldSize;
uniform float waterLayer;
uniform float waterfallLayer;   // the waterfall texture's layer
uniform int waterActive;        // 0: no water field in this zone
uniform int waterHasOcean;      // 1: open sea beyond the edge of the world
uniform int waterDebug;         // 0 off, 1 depth and sea, 2 flow
uniform float waterMotion;      // 1 the water moves, 0 still (map view)
// Repeating value noise (Graphics::WaterNoiseTexels): R value, GB slope
uniform sampler2D waterNoise;

// Lattice cells across the noise texture, and the range its slope is
// stored in (as Graphics::WaterNoiseTexels makes it)
const float sNoiseCells = 64.0;
const float sNoiseSlopeRange = 2.0;
// Waves move the surface up to this far from the camera (metres), fading
// out over the last stretch: beyond, they are too small to see
const float sWaveFade = 400.0;
const float sWaveReach = 500.0;

// Value noise (0 to 1) and its slope, p in lattice cells. The vertex
// shaders take the full-size texture (they have no mipmap level of their
// own); fragment shaders the level fitting the pixel, so far water does
// not shimmer.
vec3 NoiseAndSlope(vec2 p, bool vertexStage)
{
    vec2 uv = p / sNoiseCells;
    vec4 t = vertexStage ? textureLod(waterNoise, uv, 0.0) : texture(waterNoise, uv);
    return vec3(t.r, (t.gb * 2.0 - 1.0) * sNoiseSlopeRange);
}

// Game units on the map (x east, y north) of a world position
vec2 WaterGamePosition(vec3 worldPosition)
{
    return vec2(worldPosition.x, -worldPosition.z) * 100.0;
}

vec4 WaterFieldAt(vec2 game)
{
    vec2 uv = (game - waterFieldOrigin) / waterFieldSize;
    // Beyond the field, far out: deep open sea, if the zone has any
    if (any(lessThan(uv, vec2(0.0))) || any(greaterThan(uv, vec2(1.0))))
        return waterHasOcean == 1 ? vec4(1.0, 1.0, 0.5, 0.5) : vec4(0.0, 0.0, 0.5, 0.5);
    return texture(waterField, uv);
}

// How much a waterfall churns the water here, 0 to 1
float WaterFoamAt(vec2 game)
{
    vec2 uv = (game - waterFieldOrigin) / waterFieldSize;
    if (any(lessThan(uv, vec2(0.0))) || any(greaterThan(uv, vec2(1.0)))) return 0.0;
    return texture(waterFoam, uv).r;
}

bool IsWaterFace(float layer)
{
    return waterActive == 1 && abs(layer - waterLayer) < 0.5;
}

// Falling water: the waterfall texture's faces, and water faces that are
// not lying flat (the sheet of a waterfall model can have the water
// texture). normalWorld: the face's normal in world space.
bool IsFallingWater(float layer, vec3 normalWorld)
{
    return (waterActive == 1 && abs(layer - waterfallLayer) < 0.5)
        || (IsWaterFace(layer) && normalWorld.y < 0.9);
}

float WaterTime()
{
    return time * waterMotion;
}

// One travelling wave: adds its height to h.x and its slope to h.yz
// (p, direction: metres on the map, x east, y north)
void AddWave(inout vec3 h, vec2 p, vec2 direction, float wavelength,
    float amplitude, float speed, float phase)
{
    float k = 6.2831853 / wavelength;
    float a = k * (dot(p, direction) - speed * WaterTime()) + phase;
    h += amplitude * vec3(sin(a), k * cos(a) * direction);
}

// A river's current (metres a second): wild mountain rivers
const float sRiverSpeed = 4.0;
// How long a flow layer slides before it starts over (seconds)
const float sFlowPeriod = 1.5;

// Noise carried along by the current (a flow map: two layers, each sliding
// with the current for a period and then starting over somewhere else,
// crossfaded so neither jump shows). Unlike waves drawn along the flow's
// direction it stays smooth where the direction turns: no swirls at the
// banks and bends. Its value (0 to 1) and slope per metre. p: metres;
// flow: direction and strength.
vec3 FlowNoise(vec2 p, vec2 flow, float scale, float seed, bool vertexStage)
{
    float t = WaterTime() / sFlowPeriod;
    vec3 sum = vec3(0.0);
    for (int i = 0; i < 2; i++)
    {
        float layer = t + 0.5 * float(i);
        float phase = fract(layer);
        float weight = 1.0 - abs(2.0 * phase - 1.0);
        vec2 q = p - flow * sRiverSpeed * sFlowPeriod * phase;
        vec3 n = NoiseAndSlope(q / scale + seed + 13.7 * floor(layer) + 31.0 * float(i), vertexStage);
        sum += weight * vec3(n.x, n.yz / scale);
    }
    return sum;
}

// The ripples on a river (or on still water, drifting slowly): their
// height and slope, only ever above the rest level, as a river lies on the
// ground (its faces are drawn over the ground's), which would show through
// every trough
vec3 RiverRipples(vec2 p, vec2 flow, bool vertexStage)
{
    if (length(flow) < 0.2)
        flow = vec2(0.08, 0.05);
    return 0.10 * FlowNoise(p, flow, 5.0, 0.0, vertexStage)
        + 0.05 * FlowNoise(p, flow, 2.0, 5.0, vertexStage);
}

// The surface's height above the water's rest level (metres) and its slope
// (x east, y north): a swell rolling in on the sea, small ripples drawn
// carried along by a river's current, both dying down towards the shore. The longest
// waves only: they move the surface, finer detail is the fragment
// shader's.
vec3 WaterWaves(vec2 game, vec4 field, bool vertexStage)
{
    vec2 p = game / 100.0;
    float depth = field.r;
    float sea = clamp(field.g * 255.0 / 254.0, 0.0, 1.0);
    vec2 flow = field.ba * 2.0 - 1.0;

    // (only what this water needs: sea, river or, at a river's mouth, both)
    vec3 swell = vec3(0.0);
    vec3 ripples = vec3(0.0);
    if (sea > 0.005)
    {
        // Deep water waves: speed = sqrt(g wavelength / 2 pi)
        AddWave(swell, p, normalize(vec2(0.80, 0.60)), 58.0, 0.30, 9.5, 0.0);
        AddWave(swell, p, normalize(vec2(0.55, 0.83)), 33.0, 0.16, 7.2, 1.7);
        AddWave(swell, p, normalize(vec2(0.97, 0.25)), 21.0, 0.08, 5.7, 4.1);
        AddWave(swell, p, normalize(vec2(0.35, 0.94)), 13.0, 0.04, 4.5, 2.6);
    }
    if (sea < 0.995)
        ripples = RiverRipples(p, flow, vertexStage);

    // Still at the shore itself (the first 2 to 3 m), so the water's edge
    // stays on the land's: no gap opens when a wave goes down
    float calm = smoothstep(mix(0.03, 0.04, sea), mix(0.07, 0.12, sea), depth);
    return mix(ripples, swell, sea) * calm * waterMotion;
}

// The surface's normal from its slope (world space: x east, y up, z south)
vec3 WaterNormal(vec2 slope)
{
    return normalize(vec3(-slope.x, 1.0, slope.y));
}
