// Water: the look of the faces with the water texture and of the open sea
// beyond the edge of the world (fragment shaders). The waves themselves are
// in waterWaves.glsl: the vertex shaders move the surface with them.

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

// Fine detail on the waves, too small to move the surface: its height
// (0 to 1) and slope per game unit. Drifting on the sea; carried along by
// the current on a river.
vec3 SeaDetail(vec2 game)
{
    vec2 drift = vec2(WaterTime() * 40.0, WaterTime() * 25.0);
    vec3 a = NoiseAndSlope((game + drift) / 700.0 + 17.0, false);
    vec3 b = NoiseAndSlope((game - drift * 1.7) / 260.0 + 3.0, false);
    return 0.6 * vec3(a.x, a.yz / 700.0) + 0.4 * vec3(b.x, b.yz / 260.0);
}

vec3 RiverDetail(vec2 game, vec2 flow)
{
    if (length(flow) < 0.2)
        flow = vec2(0.08, 0.05);
    vec2 p = game / 100.0;
    vec3 d = 0.6 * FlowNoise(p, flow, 1.4, 11.0, false) + 0.4 * FlowNoise(p, flow, 0.6, 23.0, false);
    // (slope per metre to per game unit)
    return vec3(d.x, d.yz / 100.0);
}

// Fine detail (ripples, foam) fades out from this far (metres): beyond, it
// is smaller than a pixel
const float sDetailFade = 150.0;
const float sDetailReach = 250.0;

// waves: the surface's height and slope, from the vertex shader
WaterLook Water(vec2 game, vec4 field, vec3 riverColor, vec3 waves, float distanceFromCamera)
{
    float depth = field.r;
    float sea = clamp(field.g * 255.0 / 254.0, 0.0, 1.0);
    vec2 flow = field.ba * 2.0 - 1.0;
    float near = 1.0 - smoothstep(sDetailFade, sDetailReach, distanceFromCamera);

    // Only what this water needs: sea, river or, at a river's mouth, both
    vec3 seaColor = vec3(0.0);
    vec3 river = vec3(0.0);
    vec3 detail = vec3(0.5, 0.0, 0.0);
    if (sea > 0.005)
    {
        // Sea: deep blue far out, lighter green-blue near the coast, grainy
        vec3 shallowSea = vec3(0.10, 0.27, 0.30);
        vec3 deepSea = vec3(0.012, 0.05, 0.11);
        seaColor = mix(shallowSea, deepSea, smoothstep(0.0, 0.8, depth));
        float grain = NoiseAndSlope(game / 90.0, false).x * 0.6
            + NoiseAndSlope(game / 37.0 + 9.0, false).x * 0.4;
        seaColor *= 0.9 + 0.2 * grain;
        if (near > 0.0)
            detail += sea * (SeaDetail(game) - vec3(0.5, 0.0, 0.0));
    }
    if (sea < 0.995)
    {
        // River: its own colour, darker where it is deep
        river = riverColor * mix(1.05, 0.75, smoothstep(0.0, 0.6, depth));
        if (near > 0.0)
            detail += (1.0 - sea) * (RiverDetail(game, flow) - vec3(0.5, 0.0, 0.0));
    }
    // Far off: the detail's average, flat
    detail = mix(vec3(0.5, 0.0, 0.0), detail, near);
    float h = detail.x;
    vec2 detailSlope = detail.yz * 150.0 * mix(0.9, 0.5, sea);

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
    // shore, rising with the waves (the detail's noise breaks both up)
    float churn = WaterFoamAt(game);
    float fallFoam = smoothstep(1.05 - churn, 1.35 - churn, h + 0.35 * churn);
    // (the surf's own fine noise, only along the sea's shore)
    float surf = (1.0 - smoothstep(0.01, 0.035, depth)) * sea * near;
    if (surf > 0.0)
    {
        vec2 drift = vec2(WaterTime() * 30.0, WaterTime() * -20.0);
        float broken = 0.6 * NoiseAndSlope((game + drift) / 60.0 + 5.0, false).x
            + 0.4 * NoiseAndSlope((game - drift) / 25.0 + 7.0, false).x;
        surf *= smoothstep(0.55, 0.8, broken + 0.4 * (waves.x + 0.1));
    }
    float foam = clamp(fallFoam + surf * 0.8, 0.0, 1.0);
    look.color = mix(look.color, vec3(0.82, 0.86, 0.88), foam);
    look.normalWorld = WaterNormal(waves.yz + detailSlope);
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
        float s = 0.65 * NoiseAndSlope(p / vec2(0.35, 2.8) + 3.0 * float(i), false).x
            + 0.35 * NoiseAndSlope(p / vec2(0.15, 1.1) + 11.0 + 3.0 * float(i), false).x;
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
