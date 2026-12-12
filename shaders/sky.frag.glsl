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
    vec4 farPoint = invViewProjection * vec4(ndc, 1.0, 1.0);
    vec3 ray = normalize(farPoint.xyz / farPoint.w - cameraPosition);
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

    color = vec4(sky, 1.0);
}
