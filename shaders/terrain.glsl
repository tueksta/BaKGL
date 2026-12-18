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
    float value;    // 0..1
    vec3 gradient;  // per metre, in the model's axes
};

// Noise at a position, one cell per `size` metres, from the three sides
// weighted by w
TerrainSample SampleTerrain(vec3 p, vec3 w, float size)
{
    vec3 x = NoiseAndSlope(p.zy / size + 3.1, false);
    vec3 y = NoiseAndSlope(p.xz / size + 7.7, false);
    vec3 z = NoiseAndSlope(p.xy / size + 1.3, false);
    TerrainSample s;
    s.value = x.x * w.x + y.x * w.y + z.x * w.z;
    s.gradient = (w.x * vec3(0.0, x.z, x.y) + w.y * vec3(y.y, 0.0, y.z) + w.z * vec3(z.y, z.z, 0.0))
        / size;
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

    TerrainSample big = SampleTerrain(local, w, 22.0);
    TerrainSample mid = SampleTerrain(local, w, 3.5);
    TerrainSample fine = SampleTerrain(local, w, 0.6);

    float slope = 1.0 - n.y;
    float rock = smoothstep(0.36, 0.6,
        slope + 0.3 * (big.value - 0.5) + 0.12 * fade * (mid.value - 0.5));

    float grey = dot(tint, vec3(0.299, 0.587, 0.114));
    vec3 ground = tint * (0.86 + 0.22 * big.value
        + fade * (0.12 * (mid.value - 0.5) + 0.16 * (fine.value - 0.5)));
    float strata = 0.5 + 0.5 * sin(local.y * 1.6 + big.value * 7.0);
    vec3 stone = mix(vec3(grey), tint, 0.35) * (0.62 + 0.2 * strata
        + fade * (0.16 * (mid.value - 0.5) + 0.2 * (fine.value - 0.5)));
    vec3 color = mix(ground, stone, rock);

    // Bumps: gentle on grass and snow, rougher on rock, none far away
    float bump = fade * mix(0.6, 1.6, rock);
    vec3 g = big.gradient * 0.8 + mid.gradient * 0.7 + fine.gradient * 0.35;
    g -= n * dot(g, n);
    detailNormal = normalize(n - bump * g);
    return color;
}
