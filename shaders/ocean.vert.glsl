#version 330 core

// The open sea beyond the edge of the world: one square at sea level
// around the camera, out to the far plane (the fragment shader keeps
// only where the water field says open sea)

#include "light.glsl"

out vec3 Position_lightSpace;
out vec3 Normal_cameraspace;
out vec3 EyeDirection_cameraspace;
out vec3 lightDirection_cameraspace;
out float DistanceFromCamera;
out vec3 WorldPosition;

uniform mat4 V;
uniform mat4 oceanViewProjection;
uniform vec2 oceanCentre;   // world x, z
uniform float oceanExtent;  // half the square's side
uniform vec3 cameraPosition_worldspace;
uniform mat4 lightSpaceMatrix;

void main()
{
    vec2 corner = vec2(gl_VertexID & 1, gl_VertexID >> 1) * 2.0 - 1.0;
    vec3 position = vec3(oceanCentre.x + corner.x * oceanExtent, 0.0,
        oceanCentre.y + corner.y * oceanExtent);
    gl_Position = oceanViewProjection * vec4(position, 1.0);
    WorldPosition = position;
    Position_lightSpace = (lightSpaceMatrix * vec4(position, 1.0)).xyz;
    vec3 positionCamera = (V * vec4(position, 1.0)).xyz;
    EyeDirection_cameraspace = normalize(-positionCamera);
    lightDirection_cameraspace = -1 * normalize((V * vec4(light.mDirection, 0)).xyz);
    Normal_cameraspace = normalize((V * vec4(0.0, 1.0, 0.0, 0.0)).xyz);
    DistanceFromCamera = distance(position, cameraPosition_worldspace);
}
