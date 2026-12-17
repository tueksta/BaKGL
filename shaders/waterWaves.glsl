// The water field and the waves on the water, shared by the vertex shaders
// (which move the surface) and the fragment shaders (which light it).
// Field (Game::WaterSurvey::Field): R depth (1 = 64 m or more from the
// shore), G sea (255 exactly: the open sea surface is drawn there), BA flow
// towards the sea, 0.5 = none

#include "time.glsl"

uniform sampler2D waterField;
uniform vec2 waterFieldOrigin;  // game units
uniform vec2 waterFieldSize;
uniform float waterLayer;
uniform int waterActive;        // 0: no water field in this zone
uniform int waterHasOcean;      // 1: open sea beyond the edge of the world
uniform int waterDebug;         // 0 off, 1 depth and sea, 2 flow
uniform float waterMotion;      // 1 the water moves, 0 still (map view)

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

bool IsWaterFace(float layer)
{
    return waterActive == 1 && abs(layer - waterLayer) < 0.5;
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

// The surface's height above the water's rest level (metres) and its slope
// (x east, y north): a swell rolling in on the sea, small ripples drawn
// along a river's flow, both dying down towards the shore. The longest
// waves only: they move the surface, finer detail is the fragment
// shader's.
vec3 WaterWaves(vec2 game, vec4 field)
{
    vec2 p = game / 100.0;
    float depth = field.r;
    float sea = clamp(field.g * 255.0 / 254.0, 0.0, 1.0);
    vec2 flow = field.ba * 2.0 - 1.0;

    vec3 swell = vec3(0.0);
    // Deep water waves: speed = sqrt(g wavelength / 2 pi)
    AddWave(swell, p, normalize(vec2(0.80, 0.60)), 58.0, 0.30, 9.5, 0.0);
    AddWave(swell, p, normalize(vec2(0.55, 0.83)), 33.0, 0.16, 7.2, 1.7);
    AddWave(swell, p, normalize(vec2(0.97, 0.25)), 21.0, 0.08, 5.7, 4.1);
    AddWave(swell, p, normalize(vec2(0.35, 0.94)), 13.0, 0.04, 4.5, 2.6);

    // Ripples only ever rise above the rest level: a river lies on the
    // ground (its faces are drawn over the ground's), which would show
    // through every trough
    vec3 ripples = vec3(0.0);
    if (length(flow) > 0.2)
    {
        ripples.x = 0.06 + 0.04 + 0.04;
        vec2 along = normalize(flow);
        vec2 across = vec2(-along.y, along.x);
        AddWave(ripples, p, along, 11.0, 0.06, 1.6, 0.0);
        AddWave(ripples, p, normalize(along + 0.4 * across), 8.0, 0.04, 1.4, 2.3);
        AddWave(ripples, p, normalize(along - 0.5 * across), 9.5, 0.04, 1.5, 4.9);
    }
    else
    {
        ripples.x = 0.04 + 0.03;
        AddWave(ripples, p, normalize(vec2(0.6, 0.8)), 10.0, 0.04, 0.6, 0.0);
        AddWave(ripples, p, normalize(vec2(-0.7, 0.7)), 7.0, 0.03, 0.5, 3.0);
    }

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
