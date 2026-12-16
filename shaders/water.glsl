// Water: the faces with the water texture, and the open sea beyond the
// edge of the world, from the water field (Game::WaterSurvey::Field)
// R depth (1 = 64 m or more from the shore), G sea (255 exactly: the open
// sea surface is drawn there), BA flow towards the sea, 0.5 = none

#include "noise.glsl"

uniform sampler2D waterField;
uniform vec2 waterFieldOrigin;  // game units
uniform vec2 waterFieldSize;
uniform float waterLayer;
uniform int waterActive;        // 0: no water field in this zone
uniform int waterHasOcean;      // 1: open sea beyond the edge of the world
uniform int waterDebug;         // 0 off, 1 depth and sea, 2 flow
uniform float time;             // seconds
uniform mat4 V;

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

// Debug colours: green river to blue sea, brighter the shallower (1);
// stripes moving with the flow, grey without (2)
vec3 WaterDebugColor(vec2 game, vec4 field)
{
    if (waterDebug == 1)
    {
        vec3 tint = mix(vec3(0.1, 0.8, 0.2), vec3(0.1, 0.3, 1.0), field.g);
        return tint * (1.0 - 0.8 * field.r);
    }
    vec2 flow = field.ba * 2.0 - 1.0;
    if (length(flow) < 0.2) return vec3(0.4);
    flow = normalize(flow);
    float stripes = step(0.5, fract(dot(game, flow) / 600.0 - time * 0.5));
    vec3 hue = 0.5 + 0.5 * cos(atan(flow.y, flow.x) + vec3(0.0, 2.1, 4.2));
    return hue * (0.35 + 0.65 * stripes);
}

struct WaterLook
{
    vec3 color;         // before lighting
    vec3 normalWorld;   // with the waves
    float glint;        // how strongly the sun glints off it, 0 to 1
};

// The sea's waves: a slow swell and smaller waves on it, drifting
float SeaHeight(vec2 game)
{
    vec2 drift = vec2(time * 40.0, time * 25.0);
    return 0.65 * ValueNoise((game + drift) / 2400.0)
        + 0.35 * ValueNoise((game - drift * 1.7) / 700.0 + 17.0);
}

// The river's ripples: streaks drawn out along the flow and moving with it
// (lazy, direction-free ripples where it does not flow)
float RiverHeight(vec2 game, vec2 flow)
{
    if (length(flow) < 0.2)
        return ValueNoise(game / 400.0 + vec2(time * 0.08, time * 0.05));
    flow = normalize(flow);
    vec2 along = vec2(dot(game, flow), dot(game, vec2(-flow.y, flow.x)));
    along.x -= time * 180.0;
    return 0.6 * ValueNoise(along / vec2(900.0, 160.0))
        + 0.4 * ValueNoise(along / vec2(380.0, 70.0) + 5.0);
}

WaterLook Water(vec2 game, vec4 field, vec3 riverColor)
{
    float depth = field.r;
    float sea = clamp(field.g * 255.0 / 254.0, 0.0, 1.0);
    vec2 flow = field.ba * 2.0 - 1.0;

    // Sea: deep blue far out, lighter green-blue near the coast; grainy, as
    // it is mostly seen from afar
    vec3 shallowSea = vec3(0.10, 0.27, 0.30);
    vec3 deepSea = vec3(0.012, 0.05, 0.11);
    vec3 seaColor = mix(shallowSea, deepSea, smoothstep(0.0, 0.8, depth));
    float grain = ValueNoise(game / 90.0) * 0.6 + ValueNoise(game / 37.0 + 9.0) * 0.4;
    seaColor *= 0.9 + 0.2 * grain;

    // River: its own colour, darker where it is deep
    vec3 river = riverColor * mix(1.05, 0.75, smoothstep(0.0, 0.6, depth));

    // Waves: the height's slope tilts the normal
    float e = 30.0;
    float h = mix(RiverHeight(game, flow), SeaHeight(game), sea);
    float hx = mix(RiverHeight(game + vec2(e, 0.0), flow), SeaHeight(game + vec2(e, 0.0)), sea);
    float hy = mix(RiverHeight(game + vec2(0.0, e), flow), SeaHeight(game + vec2(0.0, e)), sea);
    float steepness = mix(0.9, 0.6, sea);
    vec2 slope = vec2(hx - h, hy - h) / e * 150.0 * steepness;
    // World space: x east, y up, z south
    vec3 normalWorld = normalize(vec3(-slope.x, 1.0, slope.y));

    WaterLook look;
    look.color = mix(river, seaColor, sea);
    // Brighter wave crests
    look.color *= 0.9 + 0.2 * h;
    // Lighter in the shallows along the shore
    float shallows = 1.0 - smoothstep(0.0, 0.06, depth);
    look.color = mix(look.color, look.color * 1.35 + vec3(0.02, 0.03, 0.03), 0.6 * shallows);
    look.normalWorld = normalWorld;
    look.glint = mix(0.1, 0.25, sea);
    return look;
}

// The sun's glint on the water (camera space vectors; added after lighting)
vec3 WaterGlint(WaterLook look, vec3 lightCameraspace, vec3 eyeCameraspace,
    vec3 sunColor, float shadow, float distanceFromCamera)
{
    vec3 n = normalize((V * vec4(look.normalWorld, 0.0)).xyz);
    vec3 reflected = reflect(-normalize(lightCameraspace), n);
    float spec = pow(clamp(dot(normalize(eyeCameraspace), reflected), 0.0, 1.0), 200.0);
    // (fades with distance like the haze would)
    float fade = 1.0 - smoothstep(600.0, 2500.0, distanceFromCamera);
    return spec * look.glint * (1.0 - shadow) * fade * sunColor;
}
