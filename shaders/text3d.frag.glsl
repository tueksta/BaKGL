#version 330 core

in vec3 uvCoords;
layout(location = 0) out vec4 color;
#include "sceneNormal.glsl"

uniform sampler2DArray texture0;
uniform vec4 uColor;

void main() {
    WriteNoSceneNormal();
    float alpha = texture(texture0, uvCoords).a * uColor.a;
    if (alpha == 0) discard;
    color = vec4(uColor.rgb, alpha);
}
