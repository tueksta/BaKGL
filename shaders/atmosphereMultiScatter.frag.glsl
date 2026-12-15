#version 330 core

// Multiple scattering table (see atmosphere.glsl): light scattered two or
// more times, for a point at a height and a sun angle. Hillaire's
// approximation: light from all directions, scattered once more, as a
// geometric series of ever fainter orders.

#include "atmosphere.glsl"

uniform sampler2D transmittance;
uniform vec3 groundAlbedo;

in vec2 uv;
out vec4 color;

void main()
{
    float muSun = uv.x * 2.0 - 1.0;
    float r = sPlanetRadius + uv.y * (sAtmosphereRadius - sPlanetRadius);
    vec3 origin = vec3(0.0, max(r, sPlanetRadius + 0.01), 0.0);
    vec3 sun = vec3(sqrt(max(1.0 - muSun * muSun, 0.0)), muSun, 0.0);

    // Directions spread evenly over the sphere
    const int sqrtSamples = 8;
    const int steps = 20;
    vec3 secondOrder = vec3(0.0);   // light scattered twice
    vec3 transfer = vec3(0.0);      // share scattered once more
    for (int i = 0; i < sqrtSamples; ++i)
    for (int j = 0; j < sqrtSamples; ++j)
    {
        float a = (float(i) + 0.5) / float(sqrtSamples);
        float b = (float(j) + 0.5) / float(sqrtSamples);
        float theta = 2.0 * sPi * a;
        float phi = acos(1.0 - 2.0 * b);
        vec3 dir = vec3(cos(theta) * sin(phi), cos(phi), sin(theta) * sin(phi));

        float ground = RaySphere(origin, dir, sPlanetRadius);
        float top = RaySphere(origin, dir, sAtmosphereRadius);
        float rayLength = ground > 0.0 ? ground : top;
        float dt = rayLength / float(steps);
        vec3 throughput = vec3(1.0);
        vec3 L = vec3(0.0);
        vec3 f = vec3(0.0);
        for (int s = 0; s < steps; ++s)
        {
            vec3 p = origin + dir * (float(s) + 0.5) * dt;
            float pr = length(p);
            Medium m = MediumAt(pr - sPlanetRadius);
            vec3 scattering = m.rayleigh + m.mie;
            vec3 stepTransmittance = exp(-m.extinction * dt);
            float muP = dot(p / pr, sun);
            vec3 sunLight = TransmittanceToSun(transmittance, pr, muP);
            float shadow = RaySphere(p, sun, sPlanetRadius) > 0.0 ? 0.0 : 1.0;
            // isotropic phase: 1 / (4 pi)
            vec3 S = scattering * sunLight * shadow / (4.0 * sPi);
            vec3 integral = (S - S * stepTransmittance) / max(m.extinction, vec3(1e-6));
            L += throughput * integral;
            vec3 fIntegral = (scattering - scattering * stepTransmittance) / max(m.extinction, vec3(1e-6));
            f += throughput * fIntegral;
            throughput *= stepTransmittance;
        }
        // Sunlight reflected by the ground
        if (ground > 0.0)
        {
            vec3 p = origin + dir * ground;
            vec3 n = normalize(p);
            float pr = length(p);
            vec3 sunLight = TransmittanceToSun(transmittance, pr, dot(n, sun));
            L += throughput * sunLight * max(dot(n, sun), 0.0) * groundAlbedo / sPi;
        }
        float weight = 1.0 / float(sqrtSamples * sqrtSamples);
        secondOrder += L * weight;
        transfer += f * weight;
    }
    // 1 + f + f^2 + ...: all the higher orders
    vec3 psi = secondOrder / max(vec3(1.0) - transfer, vec3(1e-3));
    color = vec4(psi, 1.0);
}
