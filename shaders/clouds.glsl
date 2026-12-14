// The clouds on the top of the dome, seen from below: soft round blobs
// (several puffs per grid cell, lumpy edges from noise), drifting with the
// wind. cloudCover 0 = clear sky, 1 = nearly overcast.
// Used by sky.frag.glsl (the cloud cache) and cloudShadow.frag.glsl.

#include "noise.glsl"
#include "cloudDome.glsl"

uniform float cloudCover;
uniform vec2 cloudOffset;   // wind drift, world units
uniform float cloudScale;   // spacing of the clouds on the dome's top, world units

// The clouds at a point of the dome (world x, z): soft lobed outlines worn
// away into fractal billows. Above 0 inside a cloud, growing towards its
// thick middle.
// detail: octaves of the billows (more = finer)
float CloudField(vec2 xz, int detail)
{
    if (cloudCover <= 0.0) return -1.0;
    float cover = clamp(cloudCover, 0.0, 1.0);
    vec2 p = (xz + cloudOffset) / cloudScale;

    // Outlines: each grid cell may hold a cloud of a few overlapping lobes
    vec2 cell = floor(p);
    float envelope = -1.0;
    for (int y = -1; y <= 1; ++y)
    for (int x = -1; x <= 1; ++x)
    {
        vec2 c = cell + vec2(x, y);
        if (Hash(c + 71.3) > 0.25 + 0.75 * cover) continue;
        vec2 h = Hash2(c);
        vec2 centre = c + 0.25 + 0.5 * h;
        float size = mix(0.2, 0.36, h.x) * mix(0.8, 1.3, cover);
        for (int k = 0; k < 3; ++k)
        {
            vec2 hk = Hash2(c + float(k) * 13.1 + 5.7) - 0.5;
            vec2 lobe = centre + hk * vec2(1.6, 1.1) * size * float(k > 0);
            float r = size * (k == 0 ? 1.0 : 0.55 + 0.4 * (hk.y + 0.5));
            envelope = max(envelope, 1.0 - length(p - lobe) / r);
        }
    }
    if (envelope <= -0.6) return -1.0;

    // Fractal billows, slightly swirled
    vec2 q = p * 5.0;
    q += 0.4 * vec2(ValueNoise(q * 0.6), ValueNoise(q * 0.6 + 4.1));
    float sum = 0.0;
    float amp = 0.5;
    float norm = 0.0;
    for (int i = 0; i < detail; ++i)
    {
        sum += amp * ValueNoise(q);
        norm += amp;
        q = q * 2.13 + vec2(17.1, 9.7);
        amp *= 0.5;
    }
    return envelope + 1.3 * (sum / norm - 0.5);
}

// 0 = no cloud, 1 = cloud (soft but defined edge)
float CloudDensity(vec2 xz, int detail)
{
    return smoothstep(0.0, 0.3, CloudField(xz, detail));
}
