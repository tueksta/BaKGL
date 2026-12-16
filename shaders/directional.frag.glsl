#version 330 core

// The land and objects

#include "worldLighting.glsl"

in vec3 Position_lightSpace;
in vec3 Normal_cameraspace;
in vec3 EyeDirection_cameraspace;
in vec3 lightDirection_cameraspace;

in vec4 vertexColor;
in vec3 uvCoords;
in float texBlend;
in float DistanceFromCamera;
in vec3 WorldPosition;

out vec4 color;

uniform sampler2DArray texture0;

// The water field (see Graphics::WaterField): depth, sea, flow
uniform sampler2D waterField;
uniform vec2 waterFieldOrigin;  // game units
uniform vec2 waterFieldSize;
uniform float waterLayer;
uniform int waterDebug;         // 0 off, 1 depth and sea, 2 flow
uniform float time;

// Debug colours for the water faces: green river to blue sea, brighter
// the shallower (1); stripes moving with the flow, grey without (2)
vec3 WaterDebugColor()
{
    vec2 game = vec2(WorldPosition.x, -WorldPosition.z) * 100.0;
    vec4 field = texture(waterField, (game - waterFieldOrigin) / waterFieldSize);
    if (waterDebug == 1)
    {
        vec3 tint = mix(vec3(0.1, 0.8, 0.2), vec3(0.1, 0.3, 1.0), field.g);
        return tint * (1.0 - 0.8 * field.r);
    }
    vec2 flow = field.ba * 2.0 - 1.0;
    if (length(flow) < 0.2) return vec3(0.4);
    flow = normalize(flow);
    float stripes = step(0.5, fract(dot(game, flow) / 600.0 - time * 0.5));
    vec3 hue = 0.5 + 0.5 * cos(atan(flow.y, flow.x) + vec3(0.0, 2.1, 4.2));
    return hue * (0.35 + 0.65 * stripes);
}

void main()
{
    vec3 diffuseColor;
    float alpha;
    SurfaceColor(texture(texture0, uvCoords), vertexColor, texBlend, diffuseColor, alpha);
    if (alpha < 0.02) discard;

    if (waterDebug != 0 && abs(uvCoords.z - waterLayer) < 0.5)
    {
        color = vec4(WaterDebugColor(), 1.0);
        return;
    }

    vec3 n = Normal_cameraspace;
    vec3 l = lightDirection_cameraspace;

    // True angle to the light for the shadow (n and l are not normalised,
    // which the lighting relies on, so don't change those)
    float lightAngle = clamp(dot(normalize(n), normalize(l)), 0, 1);
    float shadow = ShadowCalculation(vec4(Position_lightSpace, 1), lightAngle);
    // Surfaces turned (almost) away from the light are already dark from
    // their lighting. The shadow map is least precise there, so fade it out
    // and let the lighting do the work: no jagged edge along the terminator.
    shadow *= smoothstep(0.05, 0.4, lightAngle);

    color = vec4(LightSurface(diffuseColor, n, l, EyeDirection_cameraspace, shadow,
        WorldPosition, DistanceFromCamera), alpha);
}
