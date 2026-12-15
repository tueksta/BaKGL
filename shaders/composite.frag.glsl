#version 330 core

// Final image of the 3D view: the scene, darkened in corners by the ambient
// occlusion, plus the god rays, then colour graded for the time of day
in vec2 uv;                     // 0 to 1 over the visible picture
out vec4 color;

// The visible picture within the scene image (which can extend past it by
// a margin): offset and size, 0 to 1
uniform vec4 viewRect;

uniform sampler2D sceneColor;
uniform sampler2D godRays;
uniform sampler2D ambientOcclusion;
uniform sampler2D sceneDepth;
uniform vec2 aoTexel;           // size of one texel of the occlusion image
uniform float aoStrength;       // 0 = off

// Colour grading
uniform float saturation;       // 1 = unchanged
uniform float contrast;         // 0 = unchanged, 1 = gentle S curve
uniform vec3 shadowTint;        // colour of the dark parts, 1 = unchanged
uniform vec3 highlightTint;     // colour of the bright parts
uniform float exposure;         // 1 = unchanged

// Occlusion blurred over 3x3 texels of the half resolution image, only
// from texels at a similar depth (so edges stay sharp)
float BlurredOcclusion(vec2 uv)
{
    float depth = texture(sceneDepth, uv).r;
    float sum = 0.0;
    float weights = 0.0;
    for (int y = -1; y <= 1; ++y)
    for (int x = -1; x <= 1; ++x)
    {
        vec2 at = uv + vec2(x, y) * aoTexel;
        float d = texture(sceneDepth, at).r;
        float w = 1.0 / (1.0 + abs(d - depth) * 4000.0);
        sum += texture(ambientOcclusion, at).r * w;
        weights += w;
    }
    return sum / weights;
}

void main()
{
    vec2 at = viewRect.xy + uv * viewRect.zw;
    vec3 c = texture(sceneColor, at).rgb;
    if (aoStrength > 0.0)
        c *= mix(1.0, BlurredOcclusion(at), aoStrength);

    vec3 rays = texture(godRays, at).rgb;
    // Light adds up, but softly near white so nothing clips harshly
    c = c + rays * (1.0 - c * 0.5);

    // Grading
    c *= exposure;
    float luma = dot(c, vec3(0.2126, 0.7152, 0.0722));
    c = mix(vec3(luma), c, saturation);
    c *= mix(shadowTint, highlightTint, smoothstep(0.05, 0.8, luma));
    c = clamp(c, 0.0, 1.0);
    c = mix(c, c * c * (3.0 - 2.0 * c), contrast);

    color = vec4(c, 1.0);
}
