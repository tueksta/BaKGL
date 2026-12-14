#version 330 core

// Cloud shadows seen from above: how much the clouds cover the sun, for a
// square of the cloud dome (where the sunlight comes through on its way to
// the ground around the party). Drawn into a texture that the land and
// sprites look up, instead of working out the clouds for every pixel.

in vec2 uv;
out vec4 color;

uniform vec2 regionOrigin;  // world x, z of the square's corner
uniform float regionSize;   // world units

#include "clouds.glsl"

void main()
{
    vec2 xz = regionOrigin + uv * regionSize;
    float cover = CloudDensity(xz, 1);
    color = vec4(cover, cover, cover, 1.0);
}
