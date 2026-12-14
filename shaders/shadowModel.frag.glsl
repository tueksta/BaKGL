#version 330 core

// Leaves cut out of the shadow like they are cut out of the picture

in vec2 uv;
in float vertexAlpha;

uniform sampler2D modelTexture;
uniform int useTexture;
uniform float baseAlpha;
uniform float alphaCutoff;   // 0 = opaque

void main()
{
    if (alphaCutoff > 0.0)
    {
        float alpha = baseAlpha * vertexAlpha;
        if (useTexture == 1) alpha *= texture(modelTexture, uv).a;
        if (alpha < alphaCutoff) discard;
    }
}
