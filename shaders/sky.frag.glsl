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
    vec3 sky = (sunLight * inScatter + fill) * day;
    // Same light level as the landscape, so the sky darkens with it at dusk
    sky *= brightness;

    sky = 1.0 - exp(-sky * exposure);

    // Night sky: very dark blue
    sky = max(sky, vec3(0.01, 0.015, 0.035));

    color = vec4(sky, 1.0);
}
