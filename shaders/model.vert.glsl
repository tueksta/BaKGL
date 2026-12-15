#version 330 core

// 3D models drawn instead of world sprites (see graphics/modelOverrides.hpp):
// one model matrix per instance. Positions are relative to worldOrigin (near
// the camera), and VP, V and lightSpaceMatrix take such positions: world
// coordinates are too large for steady depths (ModelOverrides::RelativeTo).

#include "light.glsl"
#include "heatShimmer.glsl"

layout(location = 0) in vec3 vertexPosition_modelspace;
layout(location = 1) in vec3 vertexNormal_modelspace;
layout(location = 2) in vec2 vertexUv;
layout(location = 3) in vec4 vertexColor_modelspace;
layout(location = 4) in mat4 instanceMatrix;

out vec3 Position_lightSpace;
out vec3 Normal_cameraspace;
out vec3 EyeDirection_cameraspace;
out vec3 lightDirection_cameraspace;
out vec3 WorldPosition;
out vec3 WorldNormal;
out vec4 vertexColor;
out vec2 uv;
out float DistanceFromCamera;

uniform mat4 VP;
uniform mat4 V;
uniform mat4 lightSpaceMatrix;
uniform vec3 worldOrigin;

void main()
{
    vec4 relative = instanceMatrix * vec4(vertexPosition_modelspace, 1.0);
    // For the lighting, clouds and haze, which are smooth enough for it
    WorldPosition = relative.xyz + worldOrigin;
    gl_Position = VP * relative;
    Position_lightSpace = (lightSpaceMatrix * relative).xyz;

    vec3 positionCamera = (V * relative).xyz;
    EyeDirection_cameraspace = normalize(-positionCamera);
    lightDirection_cameraspace = -normalize((V * vec4(light.mDirection, 0.0)).xyz);
    // Instances are scaled evenly, so the matrix itself turns the normals
    WorldNormal = normalize(mat3(instanceMatrix) * vertexNormal_modelspace);
    Normal_cameraspace = normalize(mat3(V) * WorldNormal);

    vertexColor = vertexColor_modelspace;
    uv = vertexUv;
    DistanceFromCamera = length(positionCamera);
    gl_Position = HeatShimmer(gl_Position, WorldPosition, DistanceFromCamera);
}
