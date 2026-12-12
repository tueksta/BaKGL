#version 330 core

// Sky colour from a simple model of light scattering in the air.
//
// Air scatters blue light much more than red (Rayleigh scattering). Looking
// up through little air, you see the scattered blue. The sunlight itself
// loses its blue on the way through the air: at noon it passes through
// little air and stays white, near sunrise and sunset it passes through
// many times more and turns orange and red. Haze (Mie scattering) adds the
// bright glow around the sun, and ozone keeps the sky overhead blue at dusk.

in vec2 ndc;
out vec4 color;

uniform mat4 invViewProjection;
uniform vec3 cameraPosition;
uniform vec3 sunDirection;  // pointing towards the sun, true elevation
uniform float brightness;   // matches the landscape's daylight, 0 to 1

// The three moons of Midkemia: direction towards each moon, its phase
// (0 new, 0.5 full) and its look
uniform vec3 moonDirection[3];
uniform float moonPhase[3];
// radians: 1.3, 0.8 and 0.4 times our Moon, shown 2.5x larger
const float moonRadius[3] = float[](0.0148, 0.0091, 0.0045);
const vec3 moonColor[3] = vec3[](
    vec3(0.92, 0.93, 0.96),   // Large Moon: silvery white
    vec3(0.95, 0.85, 0.62),   // Middle Moon: pale gold
    vec3(0.70, 0.80, 1.00));  // Small Moon: pale blue
// How far the sky has turned (radians), for the stars
uniform float skyAngle;
// Moonlight on the sky, 0 to about 1.6 with all three full and up
uniform float moonLight;
// Zone's sky colour shift (1 = Krondor blue, Timirianya is mauve)
uniform vec3 skyTint;

const float sunRadius = 0.008; // radians, shown a little larger than real

// Scattering strength per unit of air, for red, green, blue
const vec3 betaRayleigh = vec3(0.045, 0.105, 0.25);
const vec3 betaMie      = vec3(0.02);
const vec3 betaOzone    = vec3(0.035, 0.07, 0.003);
const float exposure    = 6.5;

// Relative amount of air along a direction: 1 straight up, about 29 at the
// horizon
float AirMass(float height)
{
    return 1.0 / (max(height, 0.0) + 0.035);
}

void main()
{
    vec4 farPoint = invViewProjection * vec4(ndc, 1.0, 1.0);
    vec3 ray = normalize(farPoint.xyz / farPoint.w - cameraPosition);
    vec3 sun = normalize(sunDirection);

    float viewAir = AirMass(ray.y);
    float sunAir = AirMass(sun.y);
    vec3 extinction = betaRayleigh + betaMie;

    // Colour of the sunlight after its way through the air
    vec3 sunLight = exp(-(extinction + betaOzone) * sunAir);

    // How much light the air along the view ray scatters towards the eye,
    // and in which colour, depending on the angle to the sun
    float cosAngle = dot(ray, sun);
    float phaseRayleigh = 0.75 * (1.0 + cosAngle * cosAngle);
    const float g = 0.75;
    float phaseMie = 0.25 * (1.0 - g * g) / pow(1.0 + g * g - 2.0 * g * cosAngle, 1.5);
    vec3 inScatter = (betaRayleigh * phaseRayleigh + betaMie * phaseMie)
        / extinction * (1.0 - exp(-extinction * viewAir));

    // Light scattered more than once: a soft blue fill so the sky away
    // from the sun does not go muddy at dusk
    vec3 fill = 0.05 * vec3(0.25, 0.45, 1.0)
        * (1.0 - exp(-extinction * viewAir)) / extinction * (dot(extinction, vec3(1.0)) / 3.0)
        * exp(-betaOzone * sunAir * 0.5);

    // Fade out as the sun goes below the horizon
    float day = clamp(sun.y * 6.0 + 0.4, 0.0, 1.0);
    vec3 sky = (sunLight * inScatter + fill) * day * skyTint;
    // Same light level as the landscape, so the sky darkens with it at dusk
    sky *= brightness;

    // The sun's disc, coloured by the air it shines through
    float sunDisc = smoothstep(cos(sunRadius), cos(sunRadius * 0.8), cosAngle);
    sky += sunDisc * sunLight * 8.0 * day;

    sky = 1.0 - exp(-sky * exposure);

    // Night sky: very dark blue, a little lighter in moonlight
    float night = 1.0 - smoothstep(-0.12, 0.08, sun.y);
    sky = max(sky, vec3(0.01, 0.015, 0.035) + night * moonLight * vec3(0.015, 0.025, 0.05));

    // Stars: turn with the sky, fade in at dusk, fainter in moonlight and
    // near the horizon
    float starFade = night * (1.0 - 0.5 * clamp(moonLight, 0.0, 1.0))
        * smoothstep(0.0, 0.15, ray.y);
    if (starFade > 0.0)
    {
        // Turn slower than the real sky: game time runs fast
        float starAngle = -skyAngle * 0.25;
        float ca = cos(starAngle), sa = sin(starAngle);
        vec3 starRay = vec3(ca * ray.x - sa * ray.y, sa * ray.x + ca * ray.y, ray.z);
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

    // Moons, over the sky (also faintly visible by day)
    for (int i = 0; i < 3; ++i)
    {
        vec3 m = normalize(moonDirection[i]);
        float cosM = dot(ray, m);
        float r = moonRadius[i];
        if (cosM < cos(r * 1.2)) continue;

        // Position on the disc: x right, y up, z towards the viewer
        vec3 right = normalize(cross(vec3(0.0, 1.0, 0.0), m) + vec3(1e-5));
        vec3 upv = cross(m, right);
        vec2 uv = vec2(dot(ray - m, right), dot(ray - m, upv)) / r;
        float dist = length(uv);
        float disc = 1.0 - smoothstep(0.92, 1.0, dist);
        vec3 n = vec3(uv, sqrt(max(1.0 - dot(uv, uv), 0.0)));
        // Direction of the sunlight on the moon for its phase
        float a = moonPhase[i] * 6.2831853;
        vec3 l = vec3(sin(a), 0.0, -cos(a));
        float lit = smoothstep(-0.05, 0.1, dot(n, l));
        // Darker by day, when the sky outshines it
        float visibility = mix(1.0, 0.35, 1.0 - night) * smoothstep(-0.02, 0.03, m.y);
        vec3 moon = moonColor[i] * (0.04 + 0.96 * lit);
        sky = mix(sky, max(sky, moon), disc * visibility);
    }

    color = vec4(sky, 1.0);
}
