#version 330 core

// Copies a picture into the window (a blit cannot write into the window's
// multisampled image)
in vec2 uv;
out vec4 color;

uniform sampler2D picture;

void main()
{
    color = vec4(texture(picture, uv).rgb, 1.0);
}
