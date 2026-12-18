// Hills and mountains made finer (Graphics::DetailHill): rock where steep,
// the face's own colour (grass, earth, snow) where gentle, with detail from
// the noise texture laid on from three sides, so steep faces do not smear.
// Positions are the model's own, in metres (never the world's: see the
// rule on the world's 0 point).

#include "waterWaves.glsl"

// Beyond this distance (m) the fine detail is gone (it would only flicker)
const float sTerrainDetailFade = 260.0;

struct TerrainSample
{
    float value;    // about 0..1
    vec3 gradient;  // per metre, in the model's axes
};

// Layered noise on a plane, the finest layer `size` metres a cell, each
// layer turned against the last so no grid or pattern shows
vec3 TerrainFbm(vec2 p, float size, int layers)
{
    const mat2 turn = mat2(0.80, 0.60, -0.60, 0.80);
    vec3 sum = vec3(0.0);
    float weight = 0.5;
    float total = 0.0;
    mat2 back = mat2(1.0);
    vec2 q = p / size;
    for (int i = 0; i < layers; i++)
    {
        vec3 n = NoiseAndSlope(q + vec2(5.3, 1.7) * float(i), false);
        // the slope back in the plane's own axes, per metre
        vec2 slope = back * n.yz * pow(2.0, float(i)) / size;
        sum += weight * vec3(n.x, slope);
        total += weight;
        q = turn * q * 2.0;
        back = back * transpose(turn);
        weight *= 0.5;
    }
    return sum / total;
}

// The same from the three sides, weighted by w
TerrainSample SampleTerrain(vec3 p, vec3 w, float size, int layers)
{
    vec3 x = TerrainFbm(p.zy + 3.1, size, layers);
    vec3 y = TerrainFbm(p.xz + 7.7, size, layers);
    vec3 z = TerrainFbm(p.xy + 1.3, size, layers);
    TerrainSample s;
    s.value = x.x * w.x + y.x * w.y + z.x * w.z;
    s.gradient = w.x * vec3(0.0, x.z, x.y) + w.y * vec3(y.y, 0.0, y.z) + w.z * vec3(z.y, z.z, 0.0);
    return s;
}

// The colour at a point of a hill, and its normal with the detail
vec3 TerrainMaterial(vec3 local, vec3 normalWorld, vec3 tint, float distance,
    out vec3 detailNormal)
{
    vec3 n = normalize(normalWorld);
    vec3 w = pow(abs(n), vec3(4.0));
    w /= (w.x + w.y + w.z);
    float fade = 1.0 - smoothstep(0.5 * sTerrainDetailFade, sTerrainDetailFade, distance);

    // Patches (tens of metres) and detail (a metre down to centimetres)
    TerrainSample patches = SampleTerrain(local, w, 30.0, 2);
    TerrainSample detail = SampleTerrain(local, w, 2.5, 5);

    float slope = 1.0 - n.y;
    float rock = smoothstep(0.34, 0.58,
        slope + 0.35 * (patches.value - 0.5) + 0.15 * fade * (detail.value - 0.5));

    float grey = dot(tint, vec3(0.299, 0.587, 0.114));
    vec3 ground = tint * (0.9 + 0.25 * (patches.value - 0.5)
        + fade * 0.22 * (detail.value - 0.5));
    // Rock: greyer and darker
    vec3 stone = mix(vec3(grey), tint, 0.3) * (0.66 + 0.25 * (patches.value - 0.5)
        + fade * 0.35 * (detail.value - 0.5));
    vec3 color = mix(ground, stone, rock);

    // Bumps: soft on grass and snow, rough on rock, none far away
    float bump = fade * mix(0.25, 0.9, rock);
    vec3 g = patches.gradient * 1.5 + detail.gradient;
    g -= n * dot(g, n);
    detailNormal = normalize(n - bump * g);
    return color;
}
