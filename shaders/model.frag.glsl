#version 330 core

// 3D models drawn instead of world sprites: base colour (texture, factor,
// vertex colour), leaf cut-out, both sides lit, snow in winter zones

#include "worldLighting.glsl"

in vec3 Position_lightSpace;
in vec3 Normal_cameraspace;
in vec3 EyeDirection_cameraspace;
in vec3 lightDirection_cameraspace;
in vec3 WorldPosition;
in vec3 WorldNormal;
in vec4 vertexColor;
in vec2 uv;
in float DistanceFromCamera;

layout(location = 0) out vec4 color;
#include "sceneNormal.glsl"

uniform sampler2D modelTexture;
uniform int useTexture;
uniform vec4 baseColor;
uniform float alphaCutoff;   // 0 = opaque
uniform float snow;          // 0 to 1: snow on surfaces facing up

void main()
{
    WriteSceneNormal(Normal_cameraspace);
    vec4 surface = baseColor * vertexColor;
    if (useTexture == 1) surface *= texture(modelTexture, uv);
    float alpha = 1.0;
    if (alphaCutoff > 0.0)
    {
        // Sharp cut-out edge, smoothed by alpha to coverage
        float width = max(fwidth(surface.a), 1e-4);
        alpha = clamp((surface.a - alphaCutoff) / width + 0.5, 0.0, 1.0);
        if (alpha <= 0.0) discard;
    }

    // Leaves and other thin parts are seen from both sides
    vec3 n = Normal_cameraspace;
    vec3 worldNormal = WorldNormal;
    if (!gl_FrontFacing)
    {
        n = -n;
        worldNormal = -worldNormal;
    }

    // Snow on what faces up, a little patchy
    vec3 base = surface.rgb;
    if (snow > 0.0)
    {
        float patch = fract(sin(dot(floor(WorldPosition * 1.3), vec3(12.9898, 78.233, 37.719))) * 43758.5453);
        float cover = snow * smoothstep(0.35, 0.75, worldNormal.y) * (patch < 0.8 ? 1.0 : 0.3);
        base = mix(base, vec3(0.74, 0.74, 0.76), cover);
    }

    vec3 l = lightDirection_cameraspace;
    float lightAngle = clamp(dot(normalize(n), normalize(l)), 0, 1);
    float shadow = ShadowCalculation(vec4(Position_lightSpace, 1), max(lightAngle, 0.3));

    color = vec4(LightSurface(base, n, l, EyeDirection_cameraspace, shadow,
        WorldPosition, DistanceFromCamera), alpha);
}
