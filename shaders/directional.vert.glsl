#version 330 core

#include "light.glsl"
#include "heatShimmer.glsl"
#include "waterWaves.glsl"

layout(location = 0) in vec3  vertexPosition_modelspace;
layout(location = 1) in vec3  vertexNormal_modelspace;
layout(location = 2) in vec4  vertexColor_modelspace;
layout(location = 3) in vec3  textureCoords;
layout(location = 4) in float texBlendVec;

// Output data ; will be interpolated for each fragment.
out vec3 Position_lightSpace;
out vec3 Normal_cameraspace;
out vec3 EyeDirection_cameraspace;
out vec3 lightDirection_cameraspace;

out vec4 vertexColor;
out vec3 uvCoords;
out float texBlend;
out float DistanceFromCamera;
out vec3 WorldPosition;
out vec3 NormalWorld;
// A water face's waves here: height and slope (0 elsewhere)
out vec3 WaterSurface;

// Values that stay constant for the whole mesh.
uniform mat4 MVP;
uniform mat4 V;
uniform mat4 M;
uniform vec3 cameraPosition_worldspace;
uniform mat4 lightSpaceMatrix;

void main(){
	vec3 position = vertexPosition_modelspace;
	// Position of the vertex, in worldspace : M * position
	vec3 Position_worldspace = (M * vec4(position, 1)).xyz;
	NormalWorld = normalize(mat3(M) * vertexNormal_modelspace);
	// Water lying flat moves with the waves (near the camera only)
	WaterSurface = vec3(0.0);
	if (IsWaterFace(textureCoords.z) && !IsFallingWater(textureCoords.z, NormalWorld))
	{
		float cameraDistance = distance(Position_worldspace, cameraPosition_worldspace);
		if (cameraDistance < sWaveReach)
		{
			vec2 game = WaterGamePosition(Position_worldspace);
			WaterSurface = WaterWaves(game, WaterFieldAt(game), true)
				* (1.0 - smoothstep(sWaveFade, sWaveReach, cameraDistance));
			Position_worldspace.y += WaterSurface.x;
			position += inverse(mat3(M)) * vec3(0.0, WaterSurface.x, 0.0);
		}
	}
	// Output position of the vertex, in clip space : MVP * position
	gl_Position =  MVP * vec4(position, 1);
    Position_lightSpace = (lightSpaceMatrix * vec4(Position_worldspace, 1.0)).xyz;
    WorldPosition = Position_worldspace;
	
	// Vector that goes from the vertex to the camera, in camera space.
	// In camera space, the camera is at the origin (0,0,0).
	vec3 vertexPosition_cameraspace = (V * M * vec4(position, 1)).xyz;
	EyeDirection_cameraspace = normalize(vec3(0, 0, 0) - vertexPosition_cameraspace);

	// Vector that goes from the vertex to the light, in camera space. M is ommited because it's identity.
	lightDirection_cameraspace = -1 * normalize((V * vec4(light.mDirection, 0)).xyz);
	
	// Normal of the the vertex, in camera space
    // Only correct if ModelMatrix does not scale the model ! Use its inverse transpose if not.
	Normal_cameraspace = normalize((V * M * vec4(vertexNormal_modelspace, 0)).xyz);
	
	vertexColor = vertexColor_modelspace;
    uvCoords = textureCoords.xyz;
    texBlend = texBlendVec;

    DistanceFromCamera = distance(Position_worldspace, cameraPosition_worldspace);

    gl_Position = HeatShimmer(gl_Position, Position_worldspace, DistanceFromCamera);
}
