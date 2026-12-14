#version 330 core

// Cloud shadows seen from above: how much the clouds cover the sun, for a
// square of the cloud dome (where the sunlight comes through on its way to
// the ground around the party). Drawn into a texture that the land and
// sprites look up, instead of working out the clouds for every pixel.

in vec2 uv;
out vec4 color;

uniform vec2 regionOrigin;  // world x, z of the square's corner
uniform float regionSize;   // world units

// ---- Clouds: the same field in sky.frag, directional.frag and sprite.frag
// (keep the three copies the same). The clouds sit on a large dome over the
// zone (an ellipsoid centred on it, radii domeRadii: across, up), so they
// shift as you walk. On the dome's top they are soft round blobs seen from
// below (several puffs per grid cell, lumpy edges from noise), drifting
// with the wind. cloudCover 0 = clear sky, 1 = nearly overcast.
uniform float cloudCover;
uniform vec2 cloudOffset;   // wind drift, world units
uniform float cloudScale;   // spacing of the clouds on the dome's top, world units
uniform vec3 domeCentre;    // world units, at ground level
uniform vec2 domeRadii;     // across, up; 0 = no clouds

float CloudHash(vec2 p)
{
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

vec2 CloudHash2(vec2 p)
{
    return fract(sin(vec2(dot(p, vec2(127.1, 311.7)), dot(p, vec2(269.5, 183.3)))) * 43758.5453);
}

float CloudValueNoise(vec2 p)
{
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(CloudHash(i), CloudHash(i + vec2(1, 0)), f.x),
               mix(CloudHash(i + vec2(0, 1)), CloudHash(i + vec2(1, 1)), f.x), f.y);
}

// Where a ray from inside the dome meets it; false if there is no dome
bool CloudDomeHit(vec3 origin, vec3 dir, out vec3 hit)
{
    if (domeRadii.x <= 0.0) return false;
    vec3 scale = vec3(domeRadii.x, domeRadii.y, domeRadii.x);
    vec3 o = (origin - domeCentre) / scale;
    vec3 d = dir / scale;
    float a = dot(d, d);
    float b = dot(o, d);
    float c = dot(o, o) - 1.0;
    float disc = b * b - a * c;
    if (disc < 0.0) return false;
    float t = (-b + sqrt(disc)) / a;
    if (t <= 0.0) return false;
    hit = origin + dir * t;
    return true;
}

// The clouds seen from below on the dome's top, at a point of the dome
// (world x, z): soft lobed outlines worn away into fractal billows. Above
// 0 inside a cloud, growing towards its thick middle.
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
        if (CloudHash(c + 71.3) > 0.25 + 0.75 * cover) continue;
        vec2 h = CloudHash2(c);
        vec2 centre = c + 0.25 + 0.5 * h;
        float size = mix(0.2, 0.36, h.x) * mix(0.8, 1.3, cover);
        for (int k = 0; k < 3; ++k)
        {
            vec2 hk = CloudHash2(c + float(k) * 13.1 + 5.7) - 0.5;
            vec2 lobe = centre + hk * vec2(1.6, 1.1) * size * float(k > 0);
            float r = size * (k == 0 ? 1.0 : 0.55 + 0.4 * (hk.y + 0.5));
            envelope = max(envelope, 1.0 - length(p - lobe) / r);
        }
    }
    if (envelope <= -0.6) return -1.0;

    // Fractal billows, slightly swirled
    vec2 q = p * 5.0;
    q += 0.4 * vec2(CloudValueNoise(q * 0.6), CloudValueNoise(q * 0.6 + 4.1));
    float sum = 0.0;
    float amp = 0.5;
    float norm = 0.0;
    for (int i = 0; i < detail; ++i)
    {
        sum += amp * CloudValueNoise(q);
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
// ---- end of clouds

void main()
{
    vec2 xz = regionOrigin + uv * regionSize;
    float cover = CloudDensity(xz, 1);
    color = vec4(cover, cover, cover, 1.0);
}
