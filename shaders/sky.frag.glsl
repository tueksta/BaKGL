#version 330 core

// Sky colour from a simple model of light scattering in the air.
//
// Air scatters some colours more than others (on Midkemia blue, Rayleigh
// scattering). Looking up through little air, you see the scattered colour.
// The sunlight itself loses that colour on the way through the air: at noon
// it passes through little air, near sunrise and sunset through many times
// more, which colours the dusk (red on Midkemia). Haze (Mie scattering)
// adds the glow around the sun, and ozone keeps the sky overhead blue at
// dusk. Other worlds (Timirianya) get other values for all of this.
//
// On top: the sun's disc and corona, an optional companion star, stars, and
// up to six moons or planets with phases.

in vec2 ndc;
out vec4 color;

uniform mat4 invViewProjection;
uniform vec3 cameraPosition;
uniform vec3 sunDirection;  // pointing towards the sun, true elevation
uniform float brightness;   // matches the landscape's daylight, 0 to 1

// The world's air
uniform vec3 betaRayleigh;  // scattering per unit of air, red, green, blue
uniform vec3 betaOzone;     // absorption per unit of air
uniform vec3 skyTint;       // extra colour shift from the zone palette
uniform vec3 betaMie;       // haze and dust, red, green, blue
uniform float sunAirOffset; // larger: less air along low sunlight (0.035 Earth like)
// Extra glow over the whole sky while the sun is low (Timirianya's
// blood red dusk), strongest towards the sun
uniform vec3 duskColor;
uniform float duskStrength;
// 1: exotic night sky with a bright galaxy band and a nebula (Timirianya)
uniform float exoticNight;

// The sun
uniform float sunRadius;    // radians
uniform vec3 sunColor;      // disc colour before the air
uniform vec3 coronaColor;   // glow right around the disc, 0 = none

// Companion star, radius 0 = none
uniform vec3 companionDirection;
uniform float companionRadius;
uniform vec3 companionColor;

// Moons and planets: direction, radius (radians), colour, phase (0 new,
// 0.5 full), style (0 plain, 1 banded gas giant, 2 spotted)
const int sMaxBodies = 6;
uniform int bodyCount;
uniform vec3 bodyDirection[sMaxBodies];
uniform float bodyRadius[sMaxBodies];
uniform vec3 bodyColor[sMaxBodies];
uniform float bodyPhase[sMaxBodies];
uniform float bodyStyle[sMaxBodies];

// How far the sky has turned (radians), for the stars
uniform float skyAngle;
// Light from moons and planets on the sky, 0 to about 2
uniform float moonLight;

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

// The clouds are expensive, so they are drawn into a cube texture around the
// camera a face at a time and the sky only looks them up:
//  0: normal sky, clouds from cloudCache
//  1: draw cloud cache face cacheFace (size cacheSize); out: clouds
//     premultiplied by their alpha
uniform int skyMode;
uniform int cacheFace;
uniform float cacheSize;
uniform samplerCube cloudCache;

// Clouds near the horizon, seen side on: rows of cumulus with flat bases
// and billowing tops, smaller and lower the further away. az: compass angle
// around the dome's centre, e: elevation seen from there (radians).
// Each cloud is a soft envelope (wide, flat at the bottom, heaped in the
// middle) eaten away and roughened by fractal noise; the surface direction
// for the lighting comes from how the density changes (nrm: x along the
// horizon, y up).

// Value noise that repeats every `period` along x (whole numbers), so the
// clouds around the horizon join up without a seam
float CloudPeriodicNoise(vec2 p, float period)
{
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    float x0 = mod(i.x, period);
    float x1 = mod(i.x + 1.0, period);
    return mix(mix(CloudHash(vec2(x0, i.y)), CloudHash(vec2(x1, i.y)), f.x),
               mix(CloudHash(vec2(x0, i.y + 1.0)), CloudHash(vec2(x1, i.y + 1.0)), f.x), f.y);
}

float CloudPeriodicFbm(vec2 p, float period, int octaves)
{
    float sum = 0.0;
    float amp = 0.5;
    float norm = 0.0;
    for (int i = 0; i < octaves; ++i)
    {
        sum += amp * CloudPeriodicNoise(p, period);
        norm += amp;
        p = p * 2.0 + vec2(0.0, 17.1);
        period *= 2.0;
        amp *= 0.5;
    }
    return sum / norm;
}

float SideCloudField(float x, float y, float period, float seed, float cover)
{
    const float cellW = 3.0;
    float ci = floor(x / cellW);
    float envelope = -1.0;
    for (int j = -1; j <= 1; ++j)
    {
        float c = ci + float(j);
        float cw = mod(c, period);
        vec2 h = CloudHash2(vec2(cw, seed));
        if (CloudHash(vec2(cw + 3.1, seed)) > 0.2 + 0.7 * cover) continue;
        float cx = (c + 0.25 + 0.5 * h.x) * cellW;
        float width = mix(0.6, 1.5, h.y * h.y) * mix(0.8, 1.2, cover);
        // Each cloud's own base height, not quite level: flat-ish, but no
        // ruler-straight line, and not the same for every cloud in a row
        float base = (CloudHash(vec2(cw + 5.3, seed)) - 0.5) * 0.5
            + 0.12 * (CloudPeriodicNoise(vec2(x * 2.0, seed + cw), period * cellW * 2.0) - 0.5);
        float cloudEnvelope = -1.0;
        // A few overlapping lobes, the middle one tallest
        for (int k = 0; k < 3; ++k)
        {
            vec2 hk = CloudHash2(vec2(cw * 5.0 + float(k), seed + 1.7)) - 0.5;
            float lx = cx + (k == 0 ? 0.0 : hk.x * width * 2.2);
            float lw = width * (k == 0 ? 1.0 : 0.55 + 0.4 * (hk.y + 0.5));
            float lh = lw * mix(0.9, 1.4, CloudHash(vec2(cw + float(k) * 3.3, seed + 9.7)));
            vec2 d = vec2((x - lx) / (lw * 1.5), (y - base - lh * 0.3) / (lh * 0.85));
            cloudEnvelope = max(cloudEnvelope, 1.0 - length(d));
        }
        // Soft flattened bottom
        envelope = max(envelope, min(cloudEnvelope, (y - base) * 2.5 + 0.1));
    }
    if (envelope <= -0.6) return -1.0;
    // Fractal billows, slightly swirled; repeating once around the horizon
    float qPeriod = period * cellW * 2.0;
    vec2 q = vec2(x * 2.0, y * 2.0 + seed);
    q += 0.8 * vec2(CloudPeriodicNoise(q * 0.5, qPeriod * 0.5),
                    CloudPeriodicNoise(q * 0.5 + vec2(0.0, 4.1), qPeriod * 0.5));
    float detail = CloudPeriodicFbm(q, qPeriod, 5);
    return envelope + 1.3 * (detail - 0.5);
}

float SideCloudRow(float az, float e, float base, float size, float seed, out vec2 nrm, out float thick)
{
    nrm = vec2(0.0, 1.0);
    thick = 0.0;
    float cover = clamp(cloudCover, 0.0, 1.0);
    const float cellW = 3.0;
    // A whole number of cells around the horizon, so there is no seam
    float period = max(floor(6.2831853 / size / cellW), 1.0);
    float x = az / 6.2831853 * period * cellW;
    float y = (e - base) / size;
    if (y < -0.6 || y > 2.5) return 0.0;
    float f = SideCloudField(x, y, period, seed, cover);
    if (f <= -0.2) return 0.0;
    // Surface direction from the change of the density
    const float step = 0.12;
    float fx = SideCloudField(x + step, y, period, seed, cover);
    float fy = SideCloudField(x, y + step, period, seed, cover);
    nrm = -vec2(fx - f, fy - f) / step * 0.1;
    if (dot(nrm, nrm) > 0.95) nrm = normalize(nrm) * 0.975;
    // How deep inside the cloud (0 at the edge, 1 in the thick middle)
    thick = smoothstep(0.05, 0.8, f);
    // Soft but defined edge
    return smoothstep(0.0, 0.3, f);
}

float SideClouds(float az, float e, float rim, out vec2 nrm, out float thick)
{
    // Three rows: far, middle, near; nearer rows in front of farther ones
    vec2 n0, n1, n2;
    float t0, t1, t2;
    float d0 = SideCloudRow(az, e, rim + radians(1.0), radians(2.2), 11.0, n0, t0);
    float d1 = SideCloudRow(az + 0.37, e, rim + radians(4.0), radians(3.6), 23.0, n1, t1);
    float d2 = SideCloudRow(az + 1.13, e, rim + radians(9.0), radians(5.6), 37.0, n2, t2);
    float density = d2;
    nrm = n2 * d2;
    thick = t2 * d2;
    float w1 = d1 * (1.0 - density);
    density += w1;
    nrm += n1 * w1;
    thick += t1 * w1;
    float w0 = d0 * (1.0 - density);
    density += w0;
    nrm += n0 * w0;
    thick += t0 * w0;
    nrm /= max(density, 1e-4);
    // Where clouds overlap, the light has to get through all of them: the
    // thickest one counts (no bright seams along a nearer cloud's edge)
    thick = max(max(t0 * smoothstep(0.0, 0.3, d0), t1 * smoothstep(0.0, 0.3, d1)),
                t2 * smoothstep(0.0, 0.3, d2));
    return density;
}

const float exposure = 6.5;

// Relative amount of air along a direction: 1 straight up, about 29 at the
// horizon
float AirMass(float height)
{
    return 1.0 / (max(height, 0.0) + 0.035);
}

// Air along the view: capped lower, the horizon would otherwise scatter
// every colour fully and wash out
float ViewAirMass(float height)
{
    return 1.0 / (max(height, 0.0) + 0.08);
}

// Exposure that keeps the colour: scale by the brightest channel instead
// of each channel on its own, which would drive mixed light to white
vec3 ToneMap(vec3 c)
{
    float peak = max(max(c.r, c.g), c.b) + 1e-6;
    return c / peak * (1.0 - exp(-peak * exposure * 0.75));
}

float Hash(vec2 p)
{
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

// Smooth value noise for the surfaces of moons and planets
float Noise(vec2 p)
{
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(Hash(i), Hash(i + vec2(1, 0)), f.x),
               mix(Hash(i + vec2(0, 1)), Hash(i + vec2(1, 1)), f.x), f.y);
}

float Fbm(vec2 p)
{
    float sum = 0.0;
    float amp = 0.5;
    for (int i = 0; i < 5; ++i)
    {
        sum += amp * Noise(p);
        p = p * 2.03 + vec2(17.1, 9.7);
        amp *= 0.5;
    }
    return sum;
}

// A spiral galaxy seen edge on as a bright band across the sky, with a
// glowing core and dark dust lanes, and a coloured nebula
vec3 ExoticNight(vec3 dir)
{
    // Galaxy band: around a great circle, tilted against the sky's turning
    const vec3 galaxyAxis = normalize(vec3(0.35, 0.55, 0.76));
    float lat = dot(dir, galaxyAxis);
    // The galaxy's core lies in this direction within the band
    const vec3 coreHint = vec3(-0.3, 0.8, 0.3);
    vec3 e1 = normalize(coreHint - galaxyAxis * dot(coreHint, galaxyAxis));
    vec3 e2 = cross(galaxyAxis, e1);
    float lon = atan(dot(dir, e2), dot(dir, e1));
    // Noise coordinates from the position within the galaxy's plane, not
    // from the angle around it: the angle jumps from +pi to -pi, which left
    // a visible seam
    vec2 bandUV = vec2(dot(dir, e1), dot(dir, e2)) * 3.0 + lat * vec2(9.0, 13.0);
    float band = exp(-lat * lat / 0.03);
    float core = exp(-(lon * lon) / 0.3 - lat * lat / 0.03);
    float clouds = Fbm(bandUV * 1.5);
    float dust = smoothstep(0.45, 0.7, Fbm(bandUV * 2.5 + 7.0)) * exp(-lat * lat / 0.004);
    float galaxy = (band * (0.35 + 0.65 * clouds) + core * 1.2) * (1.0 - 0.85 * dust);
    vec3 galaxyColor = mix(vec3(0.55, 0.65, 1.0), vec3(1.0, 0.85, 0.65), clamp(core * 1.5, 0.0, 1.0));
    vec3 result = galaxy * galaxyColor * 0.32;

    // Nebula: a glowing cloud of magenta and teal gas
    const vec3 nebulaDir = normalize(vec3(0.55, 0.65, -0.5));
    float cosN = dot(dir, nebulaDir);
    if (cosN > 0.9)
    {
        vec3 n1 = normalize(cross(nebulaDir, vec3(0.0, 1.0, 0.0)));
        vec3 n2 = cross(nebulaDir, n1);
        vec2 uv = vec2(dot(dir, n1), dot(dir, n2)) * 9.0;
        float shape = smoothstep(0.9, 0.985, cosN);
        float gas = Fbm(uv * 0.7 + 3.0);
        float filaments = Fbm(uv * 1.2 - 5.0);
        vec3 nebula = mix(vec3(0.85, 0.2, 0.6), vec3(0.2, 0.75, 0.8), smoothstep(0.35, 0.65, filaments));
        result += nebula * shape * (0.35 + 0.65 * smoothstep(0.3, 0.7, gas)) * 0.3;
    }
    return result;
}

// Surface colour of a moon or planet at disc position uv (unit disc)
vec3 BodySurface(vec2 uv, vec3 base, float style, float seed)
{
    if (style > 0.5 && style < 1.5)
    {
        // Gas giant: tilted cloud bands with some turbulence
        float lat = uv.y * 0.95 + uv.x * 0.25;
        float turbulence = Noise(vec2(uv.x * 6.0 + seed, lat * 14.0)) * 0.35;
        float bands = sin((lat + turbulence * 0.15) * 22.0) * 0.5 + 0.5;
        float broad = sin(lat * 7.0 + 1.3) * 0.5 + 0.5;
        vec3 light = base * 1.15;
        vec3 dark = base * vec3(0.75, 0.55, 0.45);
        vec3 c = mix(dark, light, mix(bands, broad, 0.4));
        // A storm spot
        float spot = 1.0 - smoothstep(0.08, 0.16, length((uv - vec2(0.3, -0.25)) * vec2(1.0, 1.8)));
        return mix(c, vec3(0.75, 0.35, 0.22), spot * 0.8);
    }
    if (style > 1.5)
    {
        // Spotted moon (volcanic, like Io): dark and pale patches
        float n = Noise(uv * 7.0 + seed);
        float spots = smoothstep(0.62, 0.72, n);
        float pale = 1.0 - smoothstep(0.2, 0.35, Noise(uv * 4.0 - seed));
        vec3 c = mix(base, base * 0.35 + vec3(0.1, 0.05, 0.0), spots);
        return mix(c, vec3(0.95, 0.95, 0.8), pale * 0.4);
    }
    // Plain moon: soft darker "seas"
    float seas = smoothstep(0.55, 0.75, Noise(uv * 3.0 + seed));
    return base * (1.0 - 0.25 * seas);
}

void main()
{
    vec3 ray;
    if (skyMode == 1)
    {
        // Direction of this texel of the cube face (OpenGL cube layout)
        vec2 st = gl_FragCoord.xy / cacheSize * 2.0 - 1.0;
        if (cacheFace == 0) ray = vec3(1.0, -st.y, -st.x);
        else if (cacheFace == 1) ray = vec3(-1.0, -st.y, st.x);
        else if (cacheFace == 2) ray = vec3(st.x, 1.0, st.y);
        else if (cacheFace == 3) ray = vec3(st.x, -1.0, -st.y);
        else if (cacheFace == 4) ray = vec3(st.x, -st.y, 1.0);
        else ray = vec3(-st.x, -st.y, -1.0);
        ray = normalize(ray);
    }
    else
    {
        vec4 farPoint = invViewProjection * vec4(ndc, 1.0, 1.0);
        ray = normalize(farPoint.xyz / farPoint.w - cameraPosition);
    }
    vec3 sun = normalize(sunDirection);

    float viewAir = ViewAirMass(ray.y);
    float sunAir = 1.0 / (max(sun.y, 0.0) + sunAirOffset);
    vec3 extinction = betaRayleigh + betaMie;

    // Colour of the sunlight after its way through the air
    vec3 sunLight = exp(-(extinction + betaOzone) * sunAir);

    // How much light the air along the view ray scatters towards the eye,
    // and in which colour, depending on the angle to the sun
    float cosAngle = dot(ray, sun);
    float phaseRayleigh = 0.75 * (1.0 + cosAngle * cosAngle);
    const float g = 0.75;
    float phaseMie = 0.25 * (1.0 - g * g) / pow(1.0 + g * g - 2.0 * g * cosAngle, 1.5);
    vec3 viewScatter = 1.0 - exp(-extinction * viewAir);
    vec3 inScatter = (betaRayleigh * phaseRayleigh + betaMie * phaseMie)
        / extinction * viewScatter;

    // Light scattered more than once: a soft fill in the air's own colour,
    // so the sky away from the sun does not go muddy at dusk
    vec3 fillColor = betaRayleigh / max(max(betaRayleigh.r, betaRayleigh.g), betaRayleigh.b);
    vec3 fill = 0.05 * fillColor * viewScatter / extinction
        * (dot(extinction, vec3(1.0)) / 3.0)
        * exp(-betaOzone * sunAir * 0.5);

    // Fade out as the sun goes below the horizon
    float day = clamp(sun.y * 6.0 + 0.4, 0.0, 1.0);
    vec3 sky = (sunLight * inScatter + fill) * day * skyTint;
    // Same light level as the landscape, so the sky darkens with it at dusk
    sky *= brightness;

    if (duskStrength > 0.0)
    {
        vec3 sunFlat = normalize(vec3(sun.x, 0.0, sun.z) + vec3(1e-5));
        vec3 rayFlat = normalize(vec3(ray.x, 0.0, ray.z) + vec3(1e-5));
        float facing = max(dot(rayFlat, sunFlat), 0.0);
        float low = 1.0 - smoothstep(0.0, 0.4, sun.y);
        float up = max(ray.y, 0.0);
        sky += duskColor * duskStrength * low * clamp(sun.y * 10.0 + 1.0, 0.0, 1.0)
            * (0.35 + 0.65 * pow(facing, 1.5)) * (1.0 - 0.6 * up);
    }

    // The sun's disc, coloured by the air it shines through, and its corona
    float angleToSun = acos(clamp(cosAngle, -1.0, 1.0));
    float sunDisc = 1.0 - smoothstep(sunRadius * 0.85, sunRadius, angleToSun);
    sky += sunDisc * sunLight * sunColor * 8.0 * day;
    float corona = exp(-max(angleToSun - sunRadius, 0.0) / (sunRadius * 1.5));
    sky += (1.0 - sunDisc) * corona * coronaColor * sunLight * 0.8 * day;

    // Companion star
    if (companionRadius > 0.0)
    {
        vec3 companion = normalize(companionDirection);
        float angleToCompanion = acos(clamp(dot(ray, companion), -1.0, 1.0));
        float companionAir = AirMass(companion.y);
        vec3 companionLight = exp(-(extinction + betaOzone) * companionAir);
        float companionDay = clamp(companion.y * 6.0 + 0.4, 0.0, 1.0);
        float disc = 1.0 - smoothstep(companionRadius * 0.8, companionRadius, angleToCompanion);
        float glow = exp(-max(angleToCompanion - companionRadius, 0.0) / (companionRadius * 2.5));
        sky += (disc * 4.0 + (1.0 - disc) * glow * 0.5)
            * companionColor * companionLight * companionDay;
    }

    sky = ToneMap(sky);

    // Night sky: very dark, a little lighter in moonlight
    float night = 1.0 - smoothstep(-0.12, 0.08, sun.y);
    sky = max(sky, vec3(0.01, 0.015, 0.035) + night * moonLight * 0.05 * fillColor);

    // Stars: turn with the sky (slower than real, game time runs fast),
    // fade in at dusk, fainter in moonlight and near the horizon
    float starFade = night * (1.0 - 0.5 * clamp(moonLight, 0.0, 1.0))
        * smoothstep(0.0, 0.15, ray.y);
    if (starFade > 0.0)
    {
        float starAngle = -skyAngle * 0.25;
        float ca = cos(starAngle), sa = sin(starAngle);
        vec3 starRay = vec3(ca * ray.x - sa * ray.y, sa * ray.x + ca * ray.y, ray.z);
        if (exoticNight > 0.5)
        {
            sky += ExoticNight(starRay) * starFade;
        }
        vec3 p = starRay * 300.0;
        vec3 cell = floor(p);
        float h = fract(sin(dot(cell, vec3(127.1, 311.7, 74.7))) * 43758.5453);
        if (h > 0.985)
        {
            vec3 centre = cell + 0.5 + 0.3 * (fract(vec3(h * 13.1, h * 71.7, h * 37.3)) - 0.5);
            float d = length(p - centre);
            float star = (1.0 - smoothstep(0.0, 0.45, d)) * (h - 0.985) / 0.015;
            vec3 tint = mix(vec3(0.8, 0.85, 1.0), vec3(1.0, 0.9, 0.75), fract(h * 91.3));
            sky += star * starFade * tint * 1.6;
        }
    }

    // Moons and planets, over the sky (also visible by day)
    for (int i = 0; i < bodyCount; ++i)
    {
        vec3 m = normalize(bodyDirection[i]);
        float cosM = dot(ray, m);
        float r = bodyRadius[i];
        if (cosM < cos(r * 1.2)) continue;

        // Position on the disc: x right, y up, z towards the viewer
        vec3 right = normalize(cross(vec3(0.0, 1.0, 0.0), m) + vec3(1e-5));
        vec3 upv = cross(m, right);
        vec2 uv = vec2(dot(ray - m, right), dot(ray - m, upv)) / r;
        float dist = length(uv);
        float disc = 1.0 - smoothstep(0.92, 1.0, dist);
        vec3 n = vec3(uv, sqrt(max(1.0 - dot(uv, uv), 0.0)));
        // Direction of the sunlight on the body for its phase
        float a = bodyPhase[i] * 6.2831853;
        vec3 l = vec3(sin(a), 0.0, -cos(a));
        float lit = smoothstep(-0.05, 0.1, dot(n, l));
        // Darker by day, when the sky outshines it; big planets stay clear
        float dayFade = mix(0.35, 0.8, step(0.5, bodyStyle[i]) * step(bodyStyle[i], 1.5));
        float visibility = mix(1.0, dayFade, 1.0 - night) * smoothstep(-0.02, 0.03, m.y);
        vec3 surface = BodySurface(uv, bodyColor[i], bodyStyle[i], float(i) * 17.3);
        vec3 body = surface * (0.04 + 0.96 * lit);
        sky = mix(sky, max(sky, body), disc * visibility);
    }

    // Clouds, in front of everything in the sky (sun, moons and stars)
    if (skyMode == 0)
    {
        // From the cache (premultiplied)
        vec4 cached = texture(cloudCache, ray);
        sky = sky * (1.0 - cached.a) + cached.rgb;
        color = vec4(sky, 1.0 - cached.a);
        return;
    }
    vec4 cacheOut = vec4(0.0);
    vec3 domeHit;
    if (cloudCover > 0.0 && ray.y > 0.0 && CloudDomeHit(cameraPosition, ray, domeHit))
    {
        // Seen from the dome's centre: compass angle and elevation of the
        // point. Low on the dome the clouds are seen side on, high up from
        // below; they blend between 30 and 38 degrees.
        vec3 fromCentre = domeHit - domeCentre;
        float az = atan(fromCentre.z, fromCentre.x) + cloudOffset.x / domeRadii.x;
        float e = atan(fromCentre.y, length(fromCentre.xz));
        float topWeight = smoothstep(radians(30.0), radians(38.0), e);

        vec3 skyLight = (sunLight * inScatter + fill) * day * 1.6;
        float density = 0.0;
        float cloudThick = 0.0;
        vec3 cloud = vec3(0.0);

        if (topWeight > 0.0)
        {
            vec2 at = domeHit.xz;
            float field = CloudField(at, 5);
            float topDensity = smoothstep(0.0, 0.3, field);
            if (topDensity > 0.0)
            {
                // Seen from below: thin parts let the light through, the
                // thick middles are grey; thicker towards the sun is darker
                float thick = smoothstep(0.05, 0.8, field);
                vec2 towardsSun = sun.xz / max(sun.y, 0.15);
                float sunSide = smoothstep(0.05, 0.8, CloudField(at + towardsSun * cloudScale * 0.04, 3));
                float shade = mix(1.0, 0.88, thick) * (1.0 - 0.15 * sunSide)
                    // gentle billows inside the cloud
                    * (0.93 + 0.14 * CloudValueNoise((at + cloudOffset) / cloudScale * 8.0) * thick);
                // Thin edges glow when you look towards the sun
                float silver = 1.0 + 2.5 * pow(max(cosAngle, 0.0), 6.0) * pow(1.0 - thick, 2.0);
                vec3 top = sunLight * day * shade * silver * 0.95 + skyLight * 0.25;
                cloud += top * topDensity * topWeight;
                density += topDensity * topWeight;
                cloudThick += thick * topDensity * topWeight;
            }
        }
        if (topWeight < 1.0)
        {
            vec2 nrm;
            float thick;
            // The dome stops above the ground (its lower edge at a fifth of
            // its height): the lowest clouds sit just above that edge
            float rimElevation = atan(0.2 * domeRadii.y, domeRadii.x * 0.98);
            float sideDensity = SideClouds(az, e, rimElevation, nrm, thick);
            if (sideDensity > 0.0)
            {
                // Light the cloud surface: x along the horizon, y up, z
                // towards the viewer
                vec3 outward = normalize(vec3(fromCentre.x, 0.0, fromCentre.z));
                vec3 right = vec3(-outward.z, 0.0, outward.x);
                vec3 n = vec3(nrm, sqrt(max(1.0 - dot(nrm, nrm), 0.0)));
                vec3 sunLocal = vec3(dot(sun, right), sun.y, dot(sun, -outward));
                float lambert = clamp(dot(n, normalize(sunLocal)), 0.0, 1.0);
                // Sun behind the cloud: its thin edges glow, its thick
                // middle stays dark
                // (how close the view is to the sun, not just its side)
                float behind = pow(max(cosAngle, 0.0), 8.0);
                float rim = pow(1.0 - thick, 3.0) * behind * 2.5;
                lambert *= 1.0 - 0.7 * behind;
                // Thick middles of clouds are greyer
                lambert *= mix(1.0, 0.92, thick);
                // Undersides greyer than the sunlit tops
                float underside = mix(0.8, 1.0, smoothstep(-0.6, 0.4, nrm.y));
                vec3 side = (sunLight * day * (0.4 + 0.6 * lambert + rim) * 1.0 + skyLight * 0.25)
                    * underside;
                // Far rows paler, fading into the haze
                float haze = smoothstep(0.0, radians(10.0), e);
                cloud += side * sideDensity * (1.0 - topWeight);
                density += sideDensity * (1.0 - topWeight) * mix(0.55, 1.0, haze);
                cloudThick += thick * sideDensity * (1.0 - topWeight);
            }
        }

        if (density > 0.0)
        {
            cloud = cloud / max(density, 1e-4) * brightness * skyTint;
            if (duskStrength > 0.0)
            {
                float low = 1.0 - smoothstep(0.0, 0.4, sun.y);
                cloud += duskColor * duskStrength * low * 0.5
                    * clamp(sun.y * 10.0 + 1.0, 0.0, 1.0);
            }
            cloudThick /= max(density, 1e-4);
            // At night dark shapes hiding the stars; moons light them a
            // little, and a cloud passing a moon gets a silver edge
            cloud = ToneMap(cloud) * (1.0 - night);
            if (night > 0.0)
            {
                vec3 moonLit = vec3(0.0);
                for (int i = 0; i < bodyCount; ++i)
                {
                    vec3 m = normalize(bodyDirection[i]);
                    float up = smoothstep(-0.02, 0.05, m.y);
                    // How much of the body is lit (0 new, 1 full)
                    float lit = 0.5 - 0.5 * cos(bodyPhase[i] * 6.2831853);
                    float toMoon = max(dot(ray, m), 0.0);
                    float edge = pow(toMoon, 300.0) * 1.2 + pow(toMoon, 40.0) * 0.25;
                    moonLit += bodyColor[i] * lit * up
                        * (0.02 * (1.0 - 0.5 * cloudThick) + edge * pow(1.0 - cloudThick, 2.0));
                }
                cloud += night * moonLit;
            }
            float alpha = clamp(density, 0.0, 1.0) * 0.95 * smoothstep(0.0, 0.03, ray.y);
            cacheOut = vec4(cloud * alpha, alpha);
        }
    }

    // Alpha: how open the sky is here (1 = clear, 0 = cloud), read by the
    // god rays so that only gaps between clouds let light through
    color = cacheOut;
}
