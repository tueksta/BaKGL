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
    float stretch = clamp(1.0 / max(cosTheta, 0.01), 1.0, 8.0);
    vec2 radius = 2.5 * stretch / vec2(textureSize(shadowMap, 0));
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

    if (alpha < 0.02) discard;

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

    // True angle to the light for the shadow (n and l are not normalised,
    // which the lighting above relies on, so don't change those)
    float lightAngle = clamp(dot(normalize(n), normalize(l)), 0, 1);
    float shadow = ShadowCalculation(vec4(Position_lightSpace, 1), lightAngle);
    // Surfaces turned (almost) away from the light are already dark from
    // their lighting. The shadow map is least precise there, so fade it out
    // and let the lighting do the work: no jagged edge along the terminator.
    float shadowRaw = shadow;
    shadow *= smoothstep(0.05, 0.4, lightAngle);

    vec3 litColor
        = materialAmbientColor * light.mAmbientColor
        + (1 - shadow) 
            * (cosTheta * diffuseColor * light.mDiffuseColor
            + pow(cosAlpha, 4) * materialSpecularColor * light.mSpecularColor);
    
    vec3 foggedColor = mix(fogColor, litColor, fogFactor);

    color = vec4(foggedColor, alpha);

    // TEMPORARY shadow diagnostic:
    //  red tint   = soft shadow edge (partly shadowed)
    //  white tint = fully in shadow map shadow
    //  blue tint  = flat light angle, where the shadow is faded out
    if (shadowRaw > 0.01 && shadowRaw < 0.99) color.rgb = mix(color.rgb, vec3(1, 0, 0), 0.5);
    else if (shadowRaw >= 0.99) color.rgb = mix(color.rgb, vec3(1, 1, 1), 0.3);
    if (lightAngle < 0.4) color.rgb = mix(color.rgb, vec3(0, 0, 1), 0.3);
}

