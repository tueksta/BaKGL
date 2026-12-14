#version 330 core

// Final image of the 3D view: the scene plus the post effects
in vec2 uv;
out vec4 color;

uniform sampler2D sceneColor;
uniform sampler2D godRays;

void main()
{
    vec3 scene = texture(sceneColor, uv).rgb;
    vec3 rays = texture(godRays, uv).rgb;
    // Light adds up, but softly near white so nothing clips harshly
    vec3 sum = scene + rays * (1.0 - scene * 0.5);
    color = vec4(min(sum, vec3(1.0)), 1.0);
}
