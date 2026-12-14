#version 330 core

// One triangle that covers the whole viewport, no vertex buffer needed
// (draw 3 vertices with any vertex array bound). Shared by the post effects
// and the cloud shadows.
out vec2 uv;

void main()
{
    vec2 pos = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2) * 2.0 - 1.0;
    uv = pos * 0.5 + 0.5;
    gl_Position = vec4(pos, 0.0, 1.0);
}
