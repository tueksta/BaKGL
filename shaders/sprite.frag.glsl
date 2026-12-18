#version 330 core

// Sprites: trees, people and other flat pictures turned towards the camera

#include "worldLighting.glsl"

in vec3 Position_lightSpace;
in vec3 Normal_cameraspace;
in vec3 EyeDirection_cameraspace;
in vec3 lightDirection_cameraspace;

in vec4 vertexColor;
in vec3 uvCoords;
in float texBlend;
in float DistanceFromCamera;
in vec3 WorldPosition;

layout(location = 0) out vec4 color;
#include "sceneNormal.glsl"

uniform sampler2DArray texture0;

// Smooth outlines: the texture's pixels stay sharp inside, but the edge of
// the sprite follows its alpha blended between pixels (instead of the
// pixel stair steps), and is drawn with partial coverage (alpha to
// coverage, smoothed by the multisampling)
float SmoothOutline()
{
    vec2 size = vec2(textureSize(texture0, 0).xy);
    vec2 p = uvCoords.xy * size - 0.5;
    ivec2 i0 = ivec2(floor(p));
    vec2 f = fract(p);
    int layer = int(uvCoords.z + 0.5);
    ivec2 last = ivec2(size) - 1;
    float a00 = texelFetch(texture0, ivec3(clamp(i0, ivec2(0), last), layer), 0).a;
    float a10 = texelFetch(texture0, ivec3(clamp(i0 + ivec2(1, 0), ivec2(0), last), layer), 0).a;
    float a01 = texelFetch(texture0, ivec3(clamp(i0 + ivec2(0, 1), ivec2(0), last), layer), 0).a;
    float a11 = texelFetch(texture0, ivec3(clamp(i0 + ivec2(1, 1), ivec2(0), last), layer), 0).a;
    float smoothAlpha = mix(mix(a00, a10, f.x), mix(a01, a11, f.x), f.y);
    float width = max(fwidth(smoothAlpha), 1e-4);
    return clamp((smoothAlpha - 0.5) / width + 0.5, 0.0, 1.0);
}

void main()
{
    WriteNoSceneNormal();
    vec3 diffuseColor;
    float alpha;
    SurfaceColor(texture(texture0, uvCoords), vertexColor, texBlend, diffuseColor, alpha);
    if (texBlend > 0.5 && useInstanceColor == 0)
        alpha = SmoothOutline();
    if (alpha <= 0.0) discard;

    // Sprites face the camera: no slope to correct the shadow for
    float shadow = ShadowCalculation(vec4(Position_lightSpace, 1), 1.0);

    color = vec4(LightSurface(diffuseColor, Normal_cameraspace, lightDirection_cameraspace,
        EyeDirection_cameraspace, shadow, WorldPosition, DistanceFromCamera), alpha);
}
