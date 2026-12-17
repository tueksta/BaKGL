// Water: the look of the faces with the water texture and of the open sea
// beyond the edge of the world (fragment shaders). The waves themselves are
// in waterWaves.glsl: the vertex shaders move the surface with them.

#include "noise.glsl"
#include "waterWaves.glsl"

uniform mat4 V;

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

// Fine detail on the waves, too small to move the surface: drifting on the
// sea, carried along by the current on a river
float SeaDetail(vec2 game)
{
    vec2 drift = vec2(WaterTime() * 40.0, WaterTime() * 25.0);
    return 0.6 * ValueNoise((game + drift) / 700.0 + 17.0)
        + 0.4 * ValueNoise((game - drift * 1.7) / 260.0 + 3.0);
}

float RiverDetail(vec2 game, vec2 flow)
{
    if (length(flow) < 0.2)
        flow = vec2(0.08, 0.05);
    vec2 p = game / 100.0;
    return 0.6 * FlowNoise(p, flow, 1.4, 11.0) + 0.4 * FlowNoise(p, flow, 0.6, 23.0);
}

WaterLook Water(vec2 game, vec4 field, vec3 riverColor)
{
    float depth = field.r;
    float sea = clamp(field.g * 255.0 / 254.0, 0.0, 1.0);
    vec2 flow = field.ba * 2.0 - 1.0;

    // Sea: deep blue far out, lighter green-blue near the coast, grainy
    vec3 shallowSea = vec3(0.10, 0.27, 0.30);
    vec3 deepSea = vec3(0.012, 0.05, 0.11);
    vec3 seaColor = mix(shallowSea, deepSea, smoothstep(0.0, 0.8, depth));
    float grain = ValueNoise(game / 90.0) * 0.6 + ValueNoise(game / 37.0 + 9.0) * 0.4;
    seaColor *= 0.9 + 0.2 * grain;

    // River: its own colour, darker where it is deep
    vec3 river = riverColor * mix(1.05, 0.75, smoothstep(0.0, 0.6, depth));

    // The waves' slope, and the detail on them
    vec3 waves = WaterWaves(game, field);
    float e = 30.0;
    float h = mix(RiverDetail(game, flow), SeaDetail(game), sea);
    float hx = mix(RiverDetail(game + vec2(e, 0.0), flow), SeaDetail(game + vec2(e, 0.0)), sea);
    float hy = mix(RiverDetail(game + vec2(0.0, e), flow), SeaDetail(game + vec2(0.0, e)), sea);
    vec2 detail = vec2(hx - h, hy - h) / e * 150.0 * mix(0.9, 0.5, sea);

    WaterLook look;
    look.color = mix(river, seaColor, sea);
    // Brighter wave crests; on a river the moving detail shows clearly, so
    // its flow can be seen
    look.color *= mix(0.78 + 0.44 * h, 0.9 + 0.2 * h, sea) + 0.25 * waves.x;
    // Lighter in the shallows along the shore
    float shallows = 1.0 - smoothstep(0.0, 0.06, depth);
    look.color = mix(look.color, look.color * 1.35 + vec3(0.02, 0.03, 0.03), 0.6 * shallows);
    // Foam: churned white water spreading from a waterfall's foot, carried
    // off by the current, and a thin broken line where the sea meets the
    // shore, rising with the waves
    vec2 p = game / 100.0;
    float churn = WaterFoamAt(game);
    float foamNoise = 0.6 * FlowNoise(p, length(flow) < 0.2 ? vec2(0.0) : flow, 1.6, 41.0)
        + 0.4 * FlowNoise(p, length(flow) < 0.2 ? vec2(0.0) : flow, 0.6, 57.0);
    float fallFoam = smoothstep(1.05 - churn, 1.35 - churn, foamNoise + 0.35 * churn);
    float surf = (1.0 - smoothstep(0.015, 0.05, depth)) * sea
        * smoothstep(0.45, 0.75, foamNoise + 0.4 * (waves.x + 0.3));
    float foam = clamp(fallFoam + surf * 0.8, 0.0, 1.0);
    look.color = mix(look.color, vec3(0.82, 0.86, 0.88), foam);
    look.normalWorld = WaterNormal(waves.yz + detail);
    look.glint = mix(0.1, 0.25, sea);
    return look;
}

// How fast a waterfall's water falls (metres a second)
const float sFallSpeed = 7.0;

// Streaks running down falling water, drawn out up and down, moving down
// with the water. Noise is taken in the two upright planes (x up, z up),
// each weighted by how much the face looks along its normal, so faces
// facing any way get streaks and neighbouring faces join up. 0 to 1.
float FallStreaks(vec3 world, vec3 normalWorld)
{
    float down = world.y + WaterTime() * sFallSpeed;
    vec2 weights = abs(normalWorld.zx) + 1e-3;
    weights /= weights.x + weights.y;
    float streaks = 0.0;
    for (int i = 0; i < 2; i++)
    {
        float across = i == 0 ? world.x : world.z;
        vec2 p = vec2(across, down);
        float s = 0.65 * ValueNoise(p / vec2(0.35, 2.8) + 3.0 * float(i))
            + 0.35 * ValueNoise(p / vec2(0.15, 1.1) + 11.0 + 3.0 * float(i));
        streaks += weights[i] * s;
    }
    return streaks;
}

// A waterfall: its own colour, with light streaks of white water running
// down it and darker gaps between
vec3 FallingWater(vec3 baseColor, vec3 world, vec3 normalWorld)
{
    float s = FallStreaks(world, normalWorld);
    vec3 foam = vec3(0.85, 0.9, 0.95);
    vec3 color = baseColor * (0.7 + 0.5 * s);
    return mix(color, foam, smoothstep(0.55, 0.9, s) * 0.7);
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
