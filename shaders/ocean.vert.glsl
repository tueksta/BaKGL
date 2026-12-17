#version 330 core

// The open sea beyond the edge of the world: a grid at sea level around
// the camera, out to the far plane, its lines close together near the
// camera and far apart far out, moving with the waves (the fragment shader
// keeps only where the water field says open sea)

#include "light.glsl"
#include "waterWaves.glsl"

layout(location = 0) in vec2 corner;  // -1 to 1, evenly spaced

out vec3 Position_lightSpace;
out vec3 Normal_cameraspace;
out vec3 lightDirection_cameraspace;
out vec3 WorldPosition;
// The waves here: height and slope
out vec3 WaterSurface;
// (the eye direction and distance are worked out per pixel: the square is
// kilometres wide, and they do not interpolate linearly across it)

uniform mat4 V;
uniform mat4 oceanViewProjection;
uniform vec2 oceanCentre;   // world x, z
uniform float oceanExtent;  // half the square's side
uniform mat4 lightSpaceMatrix;
uniform vec3 cameraPosition_worldspace;

void main()
{
    // Denser near the camera
    vec2 spread = sign(corner) * pow(abs(corner), vec2(3.0));
    vec3 position = vec3(oceanCentre.x + spread.x * oceanExtent, 0.0,
        oceanCentre.y + spread.y * oceanExtent);
    vec2 game = WaterGamePosition(position);
    // (near the camera only)
    WaterSurface = vec3(0.0);
    float cameraDistance = distance(position, cameraPosition_worldspace);
    if (cameraDistance < sWaveReach)
        WaterSurface = WaterWaves(game, WaterFieldAt(game), true)
            * (1.0 - smoothstep(sWaveFade, sWaveReach, cameraDistance));
    position.y += WaterSurface.x;
    gl_Position = oceanViewProjection * vec4(position, 1.0);
    WorldPosition = position;
    Position_lightSpace = (lightSpaceMatrix * vec4(position, 1.0)).xyz;
    lightDirection_cameraspace = -1 * normalize((V * vec4(light.mDirection, 0)).xyz);
    Normal_cameraspace = normalize((V * vec4(0.0, 1.0, 0.0, 0.0)).xyz);
}
