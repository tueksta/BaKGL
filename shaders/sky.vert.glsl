#version 330 core

// One triangle that covers the whole viewport, no vertex buffer needed
out vec2 ndc;

void main()
{
    vec2 pos = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2) * 2.0 - 1.0;
    ndc = pos;
    // Furthest possible depth, behind everything
    gl_Position = vec4(pos, 1.0, 1.0);
}
