#version 330 core

// The land and objects

#include "worldLighting.glsl"
#include "water.glsl"
#include "terrain.glsl"

in vec3 Position_lightSpace;
in vec3 Normal_cameraspace;
in vec3 NormalWorld;
in vec3 WaterSurface;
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
uniform mat4 M;

void main()
{
    WriteSceneNormal(Normal_cameraspace);
    vec3 diffuseColor;
    float alpha;
    SurfaceColor(texture(texture0, uvCoords), vertexColor, texBlend, diffuseColor, alpha);
    if (alpha < 0.02) discard;

    vec3 n = Normal_cameraspace;
    vec3 l = lightDirection_cameraspace;

    // Hills and mountains: the terrain material (texture coordinates are
    // the point in the model, in metres; see Graphics::DetailHill)
    if (texBlend < -0.5)
    {
        // (in the model's own directions, as the texture coordinates are:
        // a model placed turned would otherwise project its rock along its
        // steep faces, drawn out into stripes)
        mat3 model = mat3(M);
        vec3 local = vec3(uvCoords.x, -uvCoords.z - 1.0, uvCoords.y);
        vec3 detailNormal;
        diffuseColor = TerrainMaterial(local, transpose(model) * NormalWorld,
            vertexColor.rgb, DistanceFromCamera, detailNormal);
        alpha = vertexColor.a;
        n = normalize((V * vec4(model * detailNormal, 0.0)).xyz) * length(n);
    }

    // Waterfalls: streaks of water falling down them
    if (IsFallingWater(uvCoords.z, NormalWorld))
        diffuseColor = FallingWater(diffuseColor, WorldPosition, normalize(NormalWorld));
    // Water lying flat: its look from the water field, waves tilting the normal
    bool isWater = IsWaterFace(uvCoords.z) && !IsFallingWater(uvCoords.z, NormalWorld);
    WaterLook water;
    if (isWater)
    {
        vec2 game = WaterGamePosition(WorldPosition);
        vec4 field = WaterFieldAt(game);
        if (waterDebug != 0)
        {
            color = vec4(WaterDebugColor(game, field), 1.0);
            return;
        }
        water = Water(game, field, diffuseColor, WaterSurface, DistanceFromCamera);
        diffuseColor = water.color;
        n = normalize((V * vec4(water.normalWorld, 0.0)).xyz) * length(n);
    }

    // True angle to the light for the shadow (n and l are not normalised,
    // which the lighting relies on, so don't change those)
    float lightAngle = clamp(dot(normalize(n), normalize(l)), 0, 1);
    float shadow = ShadowCalculation(vec4(Position_lightSpace, 1), lightAngle);
    // Surfaces turned (almost) away from the light are already dark from
    // their lighting. The shadow map is least precise there, so fade it out
    // and let the lighting do the work: no jagged edge along the terminator.
    shadow *= smoothstep(0.05, 0.4, lightAngle);

    color = vec4(LightSurface(diffuseColor, n, l, EyeDirection_cameraspace, shadow,
        WorldPosition, DistanceFromCamera), alpha);
    if (isWater)
        color.rgb += WaterGlint(water, l, EyeDirection_cameraspace, light.mDiffuseColor,
            shadow, DistanceFromCamera);
}
