#version 330 core

// Screen space ambient occlusion: how much of the sky a point of the scene
// can see. Points in corners, under overhangs and where objects stand on
// the ground see less of it and get darker. For each pixel a few points in
// the half sphere above its surface are tested against the depth image.
// Drawn at half resolution; 1 = open, 0 = fully hidden.

in vec2 uv;
out vec4 color;

uniform sampler2D sceneDepth;
uniform sampler2D sceneNormal;  // smooth, camera space (sceneNormal.glsl)
uniform mat4 projection;
uniform mat4 inverseProjection;
uniform float radius;       // world units, far away (see SampleRadius)
uniform float maxDistance;  // no occlusion further away than this

const int sSamples = 12;

vec3 ViewPosition(vec2 at)
{
    float depth = texture(sceneDepth, at).r;
    vec4 p = inverseProjection * vec4(vec3(at, depth) * 2.0 - 1.0, 1.0);
    return p.xyz / p.w;
}

// Close by the search radius is smaller: corners, mouldings and where
// things stand on the ground. A large radius there reached into parts that
// are on screen or not depending on the view (a building's darkening
// changed while looking up and down). Further away the full radius, for
// the landscape.
float SampleRadius(float viewDistance)
{
    return radius * mix(0.25, 1.0, smoothstep(20.0, 120.0, viewDistance));
}

float Hash(vec2 p)
{
    return fract(sin(dot(p, vec2(12.9898, 78.233))) * 43758.5453);
}

void main()
{
    float depth = texture(sceneDepth, uv).r;
    if (depth >= 0.99999)
    {
        color = vec4(1.0);
        return;
    }
    vec3 position = ViewPosition(uv);
    float viewDistance = -position.z;
    if (viewDistance > maxDistance)
    {
        color = vec4(1.0);
        return;
    }
    // Surface direction from the neighbouring depths; on each axis the
    // neighbour closer in depth is used, so edges between objects do not
    // give wrong directions
    vec2 texel = 1.0 / vec2(textureSize(sceneDepth, 0));
    vec3 left = ViewPosition(uv - vec2(texel.x, 0.0));
    vec3 right = ViewPosition(uv + vec2(texel.x, 0.0));
    vec3 down = ViewPosition(uv - vec2(0.0, texel.y));
    vec3 up = ViewPosition(uv + vec2(0.0, texel.y));
    vec3 dx = abs(right.z - position.z) < abs(position.z - left.z)
        ? right - position : position - left;
    vec3 dy = abs(up.z - position.z) < abs(position.z - down.z)
        ? up - position : position - down;
    vec3 normal = normalize(cross(dx, dy));
    // The smooth direction where the scene has one: from the depth it is
    // each triangle's own, and the darkening jumped along every fold
    vec4 smoothNormal = texture(sceneNormal, uv);
    vec3 given = smoothNormal.xyz * 2.0 - 1.0;
    if (smoothNormal.a > 0.99 && length(given) > 0.5) normal = normalize(given);
    if (normal.z < 0.0) normal = -normal;

    // A random rotation per pixel (the composite blurs the grain away)
    float angle = Hash(gl_FragCoord.xy) * 6.2831853;
    vec3 randomDir = vec3(cos(angle), sin(angle), 0.0);
    vec3 tangent = normalize(randomDir - normal * dot(randomDir, normal));
    vec3 bitangent = cross(normal, tangent);
    mat3 tbn = mat3(tangent, bitangent, normal);

    float sampleRadius = SampleRadius(viewDistance);
    float occlusion = 0.0;
    int counted = 0;
    for (int i = 0; i < sSamples; ++i)
    {
        // Points spread over the half sphere, more of them close by
        float fi = float(i) + 0.5;
        float z = 1.0 - fi / float(sSamples);
        float r = sqrt(1.0 - z * z);
        float phi = fi * 2.39996323;
        vec3 dir = vec3(r * cos(phi), r * sin(phi), z);
        float scale = fi / float(sSamples);
        scale = mix(0.15, 1.0, scale * scale);
        vec3 samplePoint = position + tbn * dir * sampleRadius * scale;

        vec4 clip = projection * vec4(samplePoint, 1.0);
        vec2 at = clip.xy / clip.w * 0.5 + 0.5;
        // Off screen: nothing known there, so it does not count either way
        // (counting it as open made the screen edges lighter)
        if (at.x < 0.0 || at.x > 1.0 || at.y < 0.0 || at.y > 1.0) continue;
        ++counted;
        // The scene point seen there occludes if it rises above this
        // surface (towards its normal) and is close by. Points on the same
        // flat surface never occlude, however coarse the depth far away.
        vec3 toOccluder = ViewPosition(at) - position;
        float dist = length(toOccluder);
        float rise = dot(toOccluder, normal) / max(dist, 1e-4);
        float near = 1.0 - smoothstep(sampleRadius, sampleRadius * 2.0, dist);
        // (gentle hollows, such as those of the finer hills, do not count:
        // only what rises steeply, corners and where things stand)
        occlusion += smoothstep(0.3, 0.75, rise) * near;
    }
    float ao = counted > 0 ? 1.0 - occlusion / float(counted) : 1.0;
    // Surfaces seen almost edge on: their depth is too coarse to judge
    ao = mix(1.0, ao, smoothstep(0.015, 0.05, normal.z));
    // Fade out with distance
    ao = mix(ao, 1.0, smoothstep(maxDistance * 0.6, maxDistance, viewDistance));
    color = vec4(ao, ao, ao, 1.0);
}
