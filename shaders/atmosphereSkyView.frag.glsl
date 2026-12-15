#version 330 core

// Sky view table (see atmosphere.glsl): the colour of the sky in every
// direction around the camera, for this frame's sun, before exposure

#include "atmosphere.glsl"

uniform sampler2D transmittance;
uniform sampler2D multiScatter;
uniform vec3 sunDirection;      // towards the sun (world, y up)
uniform float cameraHeight;     // km above the ground

in vec2 uv;
out vec4 color;

void main()
{
    float r = sPlanetRadius + max(cameraHeight, 0.001);
    vec3 origin = vec3(0.0, r, 0.0);

    // Back from the table coordinates to a view direction
    float horizonCos = -sqrt(max(r * r - sPlanetRadius * sPlanetRadius, 0.0)) / r;
    float horizonAngle = acos(horizonCos);
    float zenith;
    if (uv.y < 0.5)
    {
        float coord = 1.0 - uv.y * 2.0;
        zenith = horizonAngle * (1.0 - coord * coord);
    }
    else
    {
        float coord = uv.y * 2.0 - 1.0;
        zenith = horizonAngle + (sPi - horizonAngle) * coord * coord;
    }
    float lightViewCos = 1.0 - 2.0 * uv.x * uv.x;
    // In a frame where the sun lies in the x-y plane
    vec3 sunFlat = normalize(vec3(length(sunDirection.xz), sunDirection.y, 0.0) + vec3(1e-6, 0.0, 0.0));
    float az = acos(clamp(lightViewCos, -1.0, 1.0));
    vec3 dir = vec3(sin(zenith) * cos(az), cos(zenith), sin(zenith) * sin(az));
    vec3 sun = sunFlat;

    float ground = RaySphere(origin, dir, sPlanetRadius);
    float top = RaySphere(origin, dir, sAtmosphereRadius);
    float rayLength = ground > 0.0 ? ground : top;
    const int steps = 30;
    float cosTheta = dot(dir, sun);
    float phaseR = RayleighPhase(cosTheta);
    float phaseM = MiePhase(cosTheta);

    vec3 L = vec3(0.0);
    vec3 throughput = vec3(1.0);
    float t = 0.0;
    for (int s = 0; s < steps; ++s)
    {
        // Steps grow with distance: more of them close to the camera
        float t1 = rayLength * pow((float(s) + 1.0) / float(steps), 2.0);
        float dt = t1 - t;
        vec3 p = origin + dir * (t + 0.5 * dt);
        t = t1;
        float pr = length(p);
        Medium m = MediumAt(pr - sPlanetRadius);
        float muP = dot(p / pr, sun);
        vec3 sunLight = TransmittanceToSun(transmittance, pr, muP);
        float shadow = RaySphere(p, sun, sPlanetRadius) > 0.0 ? 0.0 : 1.0;
        vec3 multi = MultiScatter(multiScatter, pr, muP);
        vec3 S = (m.rayleigh * phaseR + m.mie * phaseM) * sunLight * shadow
            + (m.rayleigh + m.mie) * multi;
        vec3 stepTransmittance = exp(-m.extinction * dt);
        L += throughput * (S - S * stepTransmittance) / max(m.extinction, vec3(1e-6));
        throughput *= stepTransmittance;
    }
    color = vec4(L, 1.0);
}
