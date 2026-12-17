#version 330 core

// The open sea beyond the edge of the world: one square at sea level
// around the camera, out to the far plane (the fragment shader keeps
// only where the water field says open sea)

#include "light.glsl"

layout(location = 0) in vec2 corner;  // -1 or 1

out vec3 Position_lightSpace;
out vec3 Normal_cameraspace;
out vec3 lightDirection_cameraspace;
out vec3 WorldPosition;
// (the eye direction and distance are worked out per pixel: the square is
// kilometres wide, and they do not interpolate linearly across it)

uniform mat4 V;
uniform mat4 oceanViewProjection;
uniform vec2 oceanCentre;   // world x, z
uniform float oceanExtent;  // half the square's side
uniform mat4 lightSpaceMatrix;

void main()
{
    vec3 position = vec3(oceanCentre.x + corner.x * oceanExtent, 0.0,
        oceanCentre.y + corner.y * oceanExtent);
    gl_Position = oceanViewProjection * vec4(position, 1.0);
    WorldPosition = position;
    Position_lightSpace = (lightSpaceMatrix * vec4(position, 1.0)).xyz;
    lightDirection_cameraspace = -1 * normalize((V * vec4(light.mDirection, 0)).xyz);
    Normal_cameraspace = normalize((V * vec4(0.0, 1.0, 0.0, 0.0)).xyz);
}
