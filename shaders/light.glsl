// The scene's light (Graphics::Light), shared by the vertex and fragment
// shaders of the land and the sprites

struct Light
{
    vec3 mDirection;        // the way the light travels (from the sun)
    vec3 mAmbientColor;
    vec3 mDiffuseColor;
    vec3 mSpecularColor;
};

uniform Light light;
