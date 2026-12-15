// Lighting of the land, objects and sprites: sunlight (or moonlight) with
// shadows from the shadow map and from passing clouds, a little shine, and
// distance haze. Shared by directional.frag.glsl and sprite.frag.glsl.

#include "light.glsl"
#include "cloudDome.glsl"
#include "atmosphere.glsl"
#include "toneMap.glsl"

uniform sampler2DShadow shadowMap;
uniform float fogStrength;
uniform vec3 fogColor;
// 1: the object has its own colour, mixed over the texture by its alpha
uniform int useInstanceColor;
uniform vec4 instanceColor;

uniform float cloudShadow;  // 0 = no cloud shadows (night, underground)
// The cloud cover seen from above for a square of the dome, worked out once
// per frame (see cloudShadow.frag.glsl)
uniform sampler2D cloudShadowMap;
uniform vec2 cloudShadowOrigin;
uniform float cloudShadowSize;

// Distance haze from the physically based atmosphere (Realistic Sky): the
// air between the camera and the surface dims it and adds the sky's colour
// near the horizon in that direction (aerial perspective). 0: the simple
// haze, fogColor by fogStrength.
uniform int physicalAir;
uniform float airKmPerUnit;     // km of air per world unit (stronger than real)
uniform float airDay;           // 1 by day; at night the haze turns to fogColor
uniform sampler2D atmosphereSkyView;
uniform float atmosphereExposure;
uniform float atmosphereCameraHeight;
uniform vec3 hazeCameraPosition;
uniform vec3 hazeSunDirection;  // towards the sun

// Colour and alpha of the surface before lighting: the vertex colour, the
// texture, or the object's own colour over the texture
void SurfaceColor(vec4 textureSample, vec4 vertexColor, float texBlend,
    out vec3 diffuseColor, out float alpha)
{
    if (useInstanceColor == 1)
    {
        diffuseColor = mix(textureSample.rgb, instanceColor.rgb, instanceColor.a);
        alpha = textureSample.a;
    }
    else
    {
        diffuseColor = mix(vertexColor.rgb, textureSample.rgb, texBlend);
        alpha = mix(vertexColor.a, textureSample.a, texBlend);
    }
}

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

// How much of the light the shadow map blocks here, 0 (lit) to 1.
// cosTheta: cosine of the angle between the surface and the light (1 for
// surfaces facing it, such as sprites)
float ShadowCalculation(vec4 fragPosLightSpace, float cosTheta)
{
    // perform perspective divide and transform to [0,1] range
    vec3 projCoords = fragPosLightSpace.xyz / fragPosLightSpace.w;
    projCoords = projCoords * 0.5 + 0.5;

    // Outside the light's view: lit
    if (projCoords.z > 1.0)
        return 0.0;

    // Slope scaled bias: surfaces the light hits at a flat angle need more,
    // or they shadow themselves in a sawtooth along the shadow map texels
    float slope = sqrt(max(1.0 - cosTheta * cosTheta, 0.0)) / max(cosTheta, 0.05);
    float bias = clamp(0.001 * slope, 0.001, 0.01);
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
    // On a surface the light hits at a flat angle one shadow texel is
    // stretched into a long strip (the teeth). Widen the soft edge by the
    // same stretch, so it covers a tooth instead of a single texel.
    float stretch = clamp(1.0 / max(cosTheta, 0.01), 1.0, 3.0);
    vec2 radius = 1.5 * stretch / vec2(textureSize(shadowMap, 0));
    float lit = 0.0;
    for (int i = 0; i < 12; ++i)
        lit += texture(shadowMap, vec3(projCoords.xy + rot * disk[i] * radius, projCoords.z - bias));

    return 1.0 - lit / 12.0;
}

// The lit and hazed colour of a surface.
// n: normal, l: towards the light, eye: towards the camera (camera space;
// n and l are not normalised, which the lighting relies on); shadow: from
// ShadowCalculation
vec3 LightSurface(vec3 diffuseColor, vec3 n, vec3 l, vec3 eye, float shadow,
    vec3 worldPosition, float distanceFromCamera)
{
    // Cosine of the angle between the normal and the light, 0 when the
    // light is level with or behind the surface
    float cosTheta = clamp(dot(n, l), 0, 1);
    // Cosine of the angle between the view and the reflected light
    vec3 reflected = reflect(-l, n);
    float cosAlpha = clamp(dot(eye, reflected), 0, 1);

    // Clouds passing in front of the sun dim the direct light
    float cloudShade = 1.0 - 0.7 * CloudShadowAt(worldPosition);

    vec3 litColor
        = diffuseColor * light.mAmbientColor
        + (1 - shadow) * cloudShade
            * (cosTheta * diffuseColor * light.mDiffuseColor
            + pow(cosAlpha, 4) * diffuseColor * light.mSpecularColor);

    if (physicalAir == 1)
    {
        vec3 dir = normalize(worldPosition - hazeCameraPosition);
        vec3 haze = ToneMap(atmosphereExposure * SkyRadiance(
            atmosphereSkyView, dir, normalize(hazeSunDirection), atmosphereCameraHeight));
        haze = mix(fogColor, haze, airDay);
        // The air near the ground, per channel: blue fades first
        vec3 extinction = MediumAt(atmosphereCameraHeight).extinction;
        vec3 transmittance = exp(-extinction * distanceFromCamera * airKmPerUnit);
        return litColor * transmittance + haze * (1.0 - transmittance);
    }
    float fogFactor = exp(-distanceFromCamera * fogStrength);
    return mix(fogColor, litColor, fogFactor);
}
