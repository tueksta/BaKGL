#version 330 core

in vec3 Position_screenspace;
centroid in vec3 uvCoords;

// Ouput data
out vec4 color;

uniform int  colorMode;
uniform vec4 blockColor;
uniform sampler2DArray texture0;

// colorMode
// 0 :: Use Texture
// 1 :: Use Solid Color
// 2 :: Use mix of texture and solid color (TintColor)
// 3 :: Use solid color with texture alpha (ReplaceColor)
// 4 :: Texture colour times solid color (MultiplyColor)

void main()
{
    vec4 textureSample = texture(texture0, uvCoords);
    vec3 textureColor  = textureSample.xyz;
    vec3 blockColorB   = blockColor.xyz;
    if (colorMode == 1) // block mode
        color = blockColor;
    else if (colorMode == 2) // tint mode
        color = vec4(
            mix(blockColorB, textureColor, .5),
            textureSample.a);
    else if (colorMode == 3) // replace mode
        color = vec4(
            blockColorB,
            textureSample.a);
    else if (colorMode == 4) // multiply mode
        color = vec4(
            textureColor * blockColorB,
            textureSample.a);
    else
        color = vec4(textureColor, textureSample.a);
}
