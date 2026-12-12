#version 330 core

// Natural sky: deep blue above, fading to a pale haze at the horizon. The horizon is brighter (and warmer at sunrise and
// sunset) towards the sun.

in vec2 ndc;
out vec4 color;

uniform mat4 invViewProjection;
uniform vec3 cameraPosition;
uniform vec3 sunDirection;  // pointing towards the sun
uniform float brightness;   // daylight, 0 at night to 1 at noon

// Natural daylight sky: deep blue overhead, pale hazy blue at the horizon
const vec3 zenithColor  = vec3(0.24, 0.45, 0.78);
const vec3 horizonColor = vec3(0.68, 0.80, 0.90);
const vec3 sunsetColor  = vec3(1.00, 0.58, 0.32);

void main()
{
    vec4 farPoint = invViewProjection * vec4(ndc, 1.0, 1.0);
    vec3 ray = normalize(farPoint.xyz / farPoint.w - cameraPosition);

    // Height above the horizon: 0 at the horizon, 1 straight up
    float up = clamp(ray.y, 0.0, 1.0);
    // Gradual fade from the horizon haze to the deep blue overhead
    float band = pow(1.0 - up, 3.0);
    vec3 sky = mix(zenithColor, horizonColor, band);

    // Only while the sun is above the horizon
    float sunUp = smoothstep(-0.05, 0.05, sunDirection.y);

    // Towards the sun the sky is brighter, mostly along the horizon
    vec3 sunHoriz = normalize(vec3(sunDirection.x, 0.0, sunDirection.z) + vec3(1e-5));
    vec3 rayHoriz = normalize(vec3(ray.x, 0.0, ray.z) + vec3(1e-5));
    float facing = max(dot(rayHoriz, sunHoriz), 0.0);
    float glow = sunUp * pow(facing, 2.0) * (0.25 + 0.45 * band);
    // Plus a soft halo around the sun itself
    float halo = sunUp * pow(max(dot(ray, sunDirection), 0.0), 16.0) * 0.5;

    // Low sun: the glow turns warm
    float lowSun = 1.0 - smoothstep(0.05, 0.4, sunDirection.y);
    vec3 glowColor = mix(vec3(1.0), sunsetColor, lowSun);

    sky = sky * (1.0 + glow) + glowColor * (glow + halo) * 0.35;
    // Away from the sun the horizon is a little dimmer
    sky *= mix(1.0, 0.8, sunUp * band * (1.0 - facing));

    color = vec4(sky * brightness, 1.0);
}
