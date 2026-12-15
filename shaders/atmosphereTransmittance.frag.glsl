#version 330 core

// Transmittance table (see atmosphere.glsl): the share of sunlight that gets
// through the air from a height and a zenith angle to space

#include "atmosphere.glsl"

in vec2 uv;
out vec4 color;

void main()
{
    float r, mu;
    TransmittanceRMu(uv, r, mu);
    vec3 origin = vec3(0.0, r, 0.0);
    vec3 dir = vec3(sqrt(max(1.0 - mu * mu, 0.0)), mu, 0.0);
    float rayLength = RaySphere(origin, dir, sAtmosphereRadius);
    const int steps = 40;
    vec3 opticalDepth = vec3(0.0);
    float dt = rayLength / float(steps);
    for (int i = 0; i < steps; ++i)
    {
        vec3 p = origin + dir * (float(i) + 0.5) * dt;
        opticalDepth += MediumAt(length(p) - sPlanetRadius).extinction * dt;
    }
    color = vec4(exp(-opticalDepth), 1.0);
}
