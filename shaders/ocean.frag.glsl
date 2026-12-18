#version 330 core

// The open sea beyond the edge of the world (see ocean.vert.glsl)

#include "worldLighting.glsl"
#include "water.glsl"

in vec3 Position_lightSpace;
in vec3 Normal_cameraspace;
in vec3 lightDirection_cameraspace;
in vec3 WorldPosition;
in vec3 WaterSurface;

uniform vec3 cameraPosition_worldspace;

layout(location = 0) out vec4 color;
#include "sceneNormal.glsl"

void main()
{
    WriteNoSceneNormal();
    // Per pixel (see ocean.vert.glsl)
    float DistanceFromCamera = distance(WorldPosition, cameraPosition_worldspace);
    vec3 EyeDirection_cameraspace = normalize(-(V * vec4(WorldPosition, 1.0)).xyz);
    vec2 game = WaterGamePosition(WorldPosition);
    vec4 field = WaterFieldAt(game);
    // Only where the field marks the open sea surface (255)
    if (field.g < 254.5 / 255.0) discard;
    if (waterDebug != 0)
    {
        color = vec4(WaterDebugColor(game, field), 1.0);
        return;
    }

    WaterLook water = Water(game, field, vec3(0.0), WaterSurface, DistanceFromCamera);
    vec3 n = normalize((V * vec4(water.normalWorld, 0.0)).xyz) * length(Normal_cameraspace);
    vec3 l = lightDirection_cameraspace;
    float lightAngle = clamp(dot(normalize(n), normalize(l)), 0, 1);
    float shadow = ShadowCalculation(vec4(Position_lightSpace, 1), lightAngle);
    shadow *= smoothstep(0.05, 0.4, lightAngle);

    color = vec4(LightSurface(water.color, n, l, EyeDirection_cameraspace, shadow,
        WorldPosition, DistanceFromCamera), 1.0);
    color.rgb += WaterGlint(water, l, EyeDirection_cameraspace, light.mDiffuseColor,
        shadow, DistanceFromCamera);
}
