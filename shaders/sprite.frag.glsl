#version 330 core

struct Light
{
    vec3 mDirection;
    vec3 mAmbientColor;
    vec3 mDiffuseColor;
    vec3 mSpecularColor;
};

in vec3 Position_lightSpace;
in vec3 Normal_cameraspace;
in vec3 EyeDirection_cameraspace;
in vec3 lightDirection_cameraspace;

in vec4 vertexColor;
in vec3 uvCoords;
in float texBlend;
in float DistanceFromCamera;

// Ouput data
out vec4 color;

uniform float fogStrength;
uniform vec3 fogColor;
uniform Light light;
uniform sampler2DArray texture0;
uniform sampler2DShadow shadowMap;
uniform mat4 lightSpaceMatrix;
uniform int useInstanceColor;
uniform vec4 instanceColor;
in vec3 WorldPosition;

// ---- Clouds: the same field in sky.frag, directional.frag and sprite.frag
// (keep the three copies the same). The clouds sit on a large dome over the
// zone (an ellipsoid centred on it, radii domeRadii: across, up), so they
// shift as you walk. On the dome's top they are soft round blobs seen from
// below (several puffs per grid cell, lumpy edges from noise), drifting
// with the wind. cloudCover 0 = clear sky, 1 = nearly overcast.
uniform float cloudCover;
uniform vec2 cloudOffset;   // wind drift, world units
uniform float cloudScale;   // spacing of the clouds on the dome's top, world units
uniform vec3 domeCentre;    // world units, at ground level
uniform vec2 domeRadii;     // across, up; 0 = no clouds

float CloudHash(vec2 p)
{
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

vec2 CloudHash2(vec2 p)
{
    return fract(sin(vec2(dot(p, vec2(127.1, 311.7)), dot(p, vec2(269.5, 183.3)))) * 43758.5453);
}

float CloudValueNoise(vec2 p)
{
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(CloudHash(i), CloudHash(i + vec2(1, 0)), f.x),
               mix(CloudHash(i + vec2(0, 1)), CloudHash(i + vec2(1, 1)), f.x), f.y);
}

// Where a ray from inside the dome meets it; false if there is no dome
bool CloudDomeHit(vec3 origin, vec3 dir, out vec3 hit)
{
    if (domeRadii.x <= 0.0) return false;
    vec3 scale = vec3(domeRadii.x, domeRadii.y, domeRadii.x);
    vec3 o = (origin - domeCentre) / scale;
    vec3 d = dir / scale;
    float a = dot(d, d);
    float b = dot(o, d);
    float c = dot(o, o) - 1.0;
    float disc = b * b - a * c;
    if (disc < 0.0) return false;
    float t = (-b + sqrt(disc)) / a;
    if (t <= 0.0) return false;
    hit = origin + dir * t;
    return true;
}

// The clouds seen from below on the dome's top, at a point of the dome
// (world x, z): soft lobed outlines worn away into fractal billows. Above
// 0 inside a cloud, growing towards its thick middle.
// detail: octaves of the billows (more = finer)
float CloudField(vec2 xz, int detail)
{
    if (cloudCover <= 0.0) return -1.0;
    float cover = clamp(cloudCover, 0.0, 1.0);
    vec2 p = (xz + cloudOffset) / cloudScale;

    // Outlines: each grid cell may hold a cloud of a few overlapping lobes
    vec2 cell = floor(p);
    float envelope = -1.0;
    for (int y = -1; y <= 1; ++y)
    for (int x = -1; x <= 1; ++x)
    {
        vec2 c = cell + vec2(x, y);
        if (CloudHash(c + 71.3) > 0.25 + 0.75 * cover) continue;
        vec2 h = CloudHash2(c);
        vec2 centre = c + 0.25 + 0.5 * h;
        float size = mix(0.2, 0.36, h.x) * mix(0.8, 1.3, cover);
        for (int k = 0; k < 3; ++k)
        {
            vec2 hk = CloudHash2(c + float(k) * 13.1 + 5.7) - 0.5;
            vec2 lobe = centre + hk * vec2(1.6, 1.1) * size * float(k > 0);
            float r = size * (k == 0 ? 1.0 : 0.55 + 0.4 * (hk.y + 0.5));
            envelope = max(envelope, 1.0 - length(p - lobe) / r);
        }
    }
    if (envelope <= -0.6) return -1.0;

    // Fractal billows, slightly swirled
    vec2 q = p * 5.0;
    q += 0.4 * vec2(CloudValueNoise(q * 0.6), CloudValueNoise(q * 0.6 + 4.1));
    float sum = 0.0;
    float amp = 0.5;
    float norm = 0.0;
    for (int i = 0; i < detail; ++i)
    {
        sum += amp * CloudValueNoise(q);
        norm += amp;
        q = q * 2.13 + vec2(17.1, 9.7);
        amp *= 0.5;
    }
    return envelope + 1.3 * (sum / norm - 0.5);
}

// 0 = no cloud, 1 = cloud (soft but defined edge)
float CloudDensity(vec2 xz, int detail)
{
    return smoothstep(0.0, 0.3, CloudField(xz, detail));
}
// ---- end of clouds

uniform float cloudShadow;  // 0 = no cloud shadows (night, underground)
// The cloud cover seen from above for a square of the dome, worked out once
// per frame (see cloudShadow.frag.glsl)
uniform sampler2D cloudShadowMap;
uniform vec2 cloudShadowOrigin;
uniform float cloudShadowSize;

// How much a cloud covers the sun at this point of the ground, 0 to 1
float CloudShadowAt(vec3 worldPosition)
{
    vec3 toSun = -normalize(light.mDirection);
    if (cloudShadow <= 0.0 || toSun.y < 0.05) return 0.0;
    vec3 hit;
    if (!CloudDomeHit(worldPosition, toSun, hit)) return 0.0;
    vec2 at = (hit.xz - cloudShadowOrigin) / cloudShadowSize;
    // (fading out at the edges of the square, far from the party)
    float edge = min(min(at.x, 1.0 - at.x), min(at.y, 1.0 - at.y));
    if (edge <= 0.0) return 0.0;
    return cloudShadow * texture(cloudShadowMap, at).r * smoothstep(0.0, 0.08, edge);
}

float ShadowCalculation(vec4 fragPosLightSpace)
{
    // perform perspective divide and transform to [0,1] range
    vec3 projCoords = fragPosLightSpace.xyz / fragPosLightSpace.w;
    projCoords = projCoords * 0.5 + 0.5;

    // Outside the light's view: lit
    if (projCoords.z > 1.0)
        return 0.0;

    const float bias = .001;
    // Soft edge: 12 lookups in a Poisson disk, rotated differently for every
    // pixel. Each lookup already blends 2x2 texels (hardware comparison with
    // linear filtering), and the per-pixel rotation turns the remaining
    // texel stair steps into fine grain that reads as a soft edge.
    const vec2 disk[12] = vec2[](
        vec2(-0.326, -0.406), vec2(-0.840, -0.074), vec2(-0.696,  0.457),
        vec2(-0.203,  0.621), vec2( 0.962, -0.195), vec2( 0.473, -0.480),
        vec2( 0.519,  0.767), vec2( 0.185, -0.893), vec2( 0.507,  0.064),
        vec2( 0.896,  0.412), vec2(-0.322, -0.933), vec2(-0.792, -0.598));
    // Interleaved gradient noise: a cheap, well spread random angle per pixel
    float noise = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
    float a = noise * 6.2831853;
    mat2 rot = mat2(cos(a), sin(a), -sin(a), cos(a));
    vec2 radius = 1.5 / vec2(textureSize(shadowMap, 0));
    float lit = 0.0;
    for (int i = 0; i < 12; ++i)
        lit += texture(shadowMap, vec3(projCoords.xy + rot * disk[i] * radius, projCoords.z - bias));

    return 1.0 - lit / 12.0;
}

void main()
{
    float fogFactor = exp(-DistanceFromCamera * fogStrength);
    
    vec4 textureSample = texture(texture0, uvCoords);
    vec3 textureColor  = textureSample.xyz;
    float textureAlpha = textureSample.a;

    vec3 diffuseColor;
    float alpha;
    if (useInstanceColor == 1)
    {
        diffuseColor = mix(textureColor, instanceColor.xyz, instanceColor.a);
        alpha = textureAlpha;
    }
    else
    {
        diffuseColor = mix(vertexColor.xyz, textureColor, texBlend);
        alpha = mix(vertexColor.a, textureAlpha, texBlend);
    }

    // Smooth outlines: the texture's pixels stay sharp inside, but the edge
    // of the sprite follows its alpha blended between pixels (instead of
    // the pixel stair steps), and is drawn with partial coverage
    // (alpha to coverage, smoothed by the multisampling)
    if (texBlend > 0.5 && useInstanceColor == 0)
    {
        vec2 size = vec2(textureSize(texture0, 0).xy);
        vec2 p = uvCoords.xy * size - 0.5;
        ivec2 i0 = ivec2(floor(p));
        vec2 f = fract(p);
        int layer = int(uvCoords.z + 0.5);
        ivec2 last = ivec2(size) - 1;
        float a00 = texelFetch(texture0, ivec3(clamp(i0, ivec2(0), last), layer), 0).a;
        float a10 = texelFetch(texture0, ivec3(clamp(i0 + ivec2(1, 0), ivec2(0), last), layer), 0).a;
        float a01 = texelFetch(texture0, ivec3(clamp(i0 + ivec2(0, 1), ivec2(0), last), layer), 0).a;
        float a11 = texelFetch(texture0, ivec3(clamp(i0 + ivec2(1, 1), ivec2(0), last), layer), 0).a;
        float smoothAlpha = mix(mix(a00, a10, f.x), mix(a01, a11, f.x), f.y);
        float width = max(fwidth(smoothAlpha), 1e-4);
        alpha = clamp((smoothAlpha - 0.5) / width + 0.5, 0.0, 1.0);
    }

    if (alpha <= 0.0) discard;

    vec3 materialAmbientColor = diffuseColor;
    vec3 materialSpecularColor = diffuseColor;

    // Normal of the computed fragment, in camera space
    vec3 n = Normal_cameraspace;
    // Direction of the light (from the fragment to the light)
    vec3 l = lightDirection_cameraspace;

    // Cosine of the angle between the normal and the light direction, 
    // clamped above 0
    //  - light is at the vertical of the triangle -> 1
    //  - light is perpendicular to the triangle -> 0
    //  - light is behind the triangle -> 0
    float cosTheta = clamp(dot(n, l), 0, 1);
    
    // Eye vector (towards the camera)
    vec3 E = EyeDirection_cameraspace;
    // Direction in which the triangle reflects the light
    vec3 R = reflect(-l, n);
    // Cosine of the angle between the Eye vector and the Reflect vector,
    // clamped to 0
    //  - Looking into the reflection -> 1
    //  - Looking elsewhere -> < 1
    float cosAlpha = clamp(dot(E, R), 0, 1);

    float shadow = ShadowCalculation(vec4(Position_lightSpace, 1));

    // Clouds passing in front of the sun dim the direct light
    float cloudShade = 1.0 - 0.7 * CloudShadowAt(WorldPosition);

    vec3 litColor
        = materialAmbientColor * light.mAmbientColor
        + (1 - shadow) * cloudShade
            * (cosTheta * diffuseColor * light.mDiffuseColor
            + pow(cosAlpha, 4) * materialSpecularColor * light.mSpecularColor);
    
    vec3 foggedColor = mix(fogColor, litColor, fogFactor);

    color = vec4(foggedColor, alpha);
}

