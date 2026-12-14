#version 330 core

// Light shafts (god rays) as a screen space effect: from every pixel, step
// towards the sun's position on the screen and add up the bright sky seen
// on the way (only open sky near the sun counts; mountains, trees and
// thick clouds block it). Drawn at half resolution.

in vec2 uv;
out vec4 color;

uniform sampler2D sceneColor;
uniform sampler2D sceneDepth;
uniform vec2 sunPosition;   // on the screen, 0 to 1 (may be outside)
uniform float aspect;       // width / height
uniform float strength;     // 0 = off

const int sSteps = 48;

void main()
{
    if (strength <= 0.0)
    {
        color = vec4(0.0);
        return;
    }
    vec2 toSun = sunPosition - uv;
    vec2 stepUv = toSun / float(sSteps) * 0.9;
    // Start a little offset per pixel, so the steps show as fine grain
    // instead of bands
    float jitter = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
    vec2 coord = uv + stepUv * jitter;
    vec3 sum = vec3(0.0);
    float weight = 1.0;
    for (int i = 0; i < sSteps; ++i)
    {
        coord += stepUv;
        if (coord.x < 0.0 || coord.x > 1.0 || coord.y < 0.0 || coord.y > 1.0)
        {
            weight *= 0.96;
            continue;
        }
        // Only open sky (nothing drawn in front of it) shines
        float depth = texture(sceneDepth, coord).r;
        if (depth >= 0.99999)
        {
            vec4 skySample = texture(sceneColor, coord);
            vec3 c = skySample.rgb;
            // Only the bright sky and glow around the sun
            vec2 d = (coord - sunPosition) * vec2(aspect, 1.0);
            float nearSun = exp(-dot(d, d) * 6.0);
            float bright = max(max(c.r, c.g), c.b);
            // Alpha: how open the sky is. Sunlit clouds near the sun glow
            // too (that looks best), open gaps a little more
            sum += c * smoothstep(0.45, 0.9, bright) * nearSun * weight
                * mix(0.8, 1.0, skySample.a);
        }
        weight *= 0.96;
    }
    color = vec4(sum / float(sSteps) * strength, 1.0);
}
