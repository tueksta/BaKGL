#version 330 core

layout(location = 0) in vec3  vertexPosition_modelspace;
layout(location = 1) in vec3  vertexNormal_modelspace;
layout(location = 2) in vec4  vertexColor_modelspace;
layout(location = 3) in vec3  textureCoords;
layout(location = 4) in float texBlendVec;

out float texBlend;
out vec3 uvCoords;
out vec4 vertexColor;

uniform mat4 lightSpaceMatrix;
uniform mat4 M;
// The water's and the waterfalls' texture layers: water casts no shadow
uniform vec2 noShadowLayers;

void main()
{
    gl_Position = lightSpaceMatrix * M * vec4(vertexPosition_modelspace, 1.0);
    // (outside the light's box: the GPU drops the face)
    if (any(lessThan(abs(textureCoords.z - noShadowLayers), vec2(0.5))))
        gl_Position = vec4(2.0, 2.0, 2.0, 1.0);

    vertexColor = vertexColor_modelspace;
    uvCoords = textureCoords.xyz;
    texBlend = texBlendVec;
}  

