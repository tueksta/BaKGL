// Heat shimmer (hot worlds): distant geometry wavers slightly. Shared by the
// vertex shaders of the land and the sprites.

uniform float heatShimmer;  // 0 = none
uniform float time;         // seconds

// clip: the vertex in clip space; world: in world space; viewDistance: from
// the camera
vec4 HeatShimmer(vec4 clip, vec3 world, float viewDistance)
{
    if (heatShimmer > 0.0)
    {
        float far = smoothstep(150.0, 600.0, viewDistance);
        clip.y += heatShimmer * far * 0.0025 * clip.w
            * sin(time * 7.0 + world.x * 0.11 + world.z * 0.07);
    }
    return clip;
}
