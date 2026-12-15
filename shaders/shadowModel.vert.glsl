#version 330 core

// 3D models in the shadow map (see model.vert.glsl): positions relative to
// the light camera, which lightSpaceMatrix takes

layout(location = 0) in vec3 vertexPosition_modelspace;
layout(location = 2) in vec2 vertexUv;
layout(location = 3) in vec4 vertexColor_modelspace;
layout(location = 4) in mat4 instanceMatrix;

out vec2 uv;
out float vertexAlpha;

uniform mat4 lightSpaceMatrix;

void main()
{
    gl_Position = lightSpaceMatrix * instanceMatrix * vec4(vertexPosition_modelspace, 1.0);
    uv = vertexUv;
    vertexAlpha = vertexColor_modelspace.a;
}
