#pragma once

// The sky (shaders/sky.frag.glsl) and the clouds: a dome of clouds over
// the zone, cached in a cube texture around the camera, and their shadows
// on the land, worked out once per frame into a small texture.

#include "graphics/atmosphere.hpp"
#include "graphics/glResources.hpp"
#include "graphics/shaderProgram.hpp"

#include <glm/glm.hpp>

#include <array>
#include <cstddef>
#include <vector>

namespace Graphics {

// The clouds (see shaders/clouds.glsl): on the top of a dome over the zone,
// centred at ground level, radii across and up (world units)
struct CloudLayer
{
    float mCover{0.0f};             // 0 clear, 1 nearly overcast
    glm::vec2 mOffset{0.0f};        // wind drift, world units
    float mScale{10000.0f};         // spacing of the clouds, world units
    glm::vec3 mDomeCentre{0.0f};
    glm::vec2 mDomeRadii{0.0f};     // 0 = no dome, no clouds

    bool IsVisible() const { return mCover > 0.0f && mDomeRadii.x > 0.0f; }
};

// A moon or planet in the sky
struct SkyBody
{
    glm::vec3 mDirection;
    float mRadius;      // radians
    glm::vec3 mColor;
    float mPhase;       // 0 new, 0.5 full
    float mStyle;       // 0 plain, 1 banded gas giant, 2 spotted
};

struct SkyState
{
    glm::vec3 mSunDirection;    // towards the sun, may be below the horizon
    float mBrightness;          // landscape daylight, 0 to 1
    std::vector<SkyBody> mBodies;   // up to SkyRenderer::sMaxBodies
    float mMoonLight;           // light from moons and planets, 0 to about 2
    float mSkyAngle;            // how far the sky has turned, radians
    glm::vec3 mTint;            // zone's sky colour shift, 1 = none
    glm::vec3 mBetaRayleigh;    // the world's air
    glm::vec3 mBetaOzone;
    glm::vec3 mBetaMie;
    float mSunAirOffset;
    glm::vec3 mDuskColor;
    float mDuskStrength;
    float mExoticNight;
    float mSunRadius;
    glm::vec3 mSunColor;
    glm::vec3 mCoronaColor;
    glm::vec3 mCompanionDirection;
    float mCompanionRadius;     // 0 = no companion star
    glm::vec3 mCompanionColor;
    CloudLayer mClouds{};
    // Sky colour from the physically based atmosphere (Graphics.Atmosphere
    // "Physical") instead of the simple model
    bool mPhysical{false};
    AtmosphereParams mAtmosphere{};
};

class SkyRenderer
{
public:
    static constexpr std::size_t sMaxBodies = 6;    // as in sky.frag.glsl

    // Texture units the land and sprite shaders read the cloud shadows
    // from, and the sky its cloud cache
    static constexpr GLuint sCloudShadowUnit = 5;
    static constexpr GLuint sCloudCacheUnit = 4;

    SkyRenderer();

    // The sky behind everything. Call after clearing, before the scene.
    // Leaves depth test, blending and the framebuffer as they were.
    void Draw(const glm::mat4& viewProjection, glm::vec3 cameraPosition, const SkyState& sky);

    // Cloud shadows for this frame: the cloud cover seen from above, for
    // the square of the dome where the sunlight passes on its way to the
    // ground around the camera. lightDirection: the way the sunlight
    // travels; strength 0 = none (night, underground).
    void UpdateCloudShadows(
        glm::vec3 lightDirection,
        const CloudLayer& clouds,
        float strength,
        glm::vec3 cameraPosition);

    // What the land and sprite shaders need for the cloud shadows (strength
    // 0 if there are none this frame)
    struct CloudShadows
    {
        GLuint mTexture;
        glm::vec2 mOrigin;      // world x, z of the square's corner
        float mSize;            // world units
        float mStrength;
    };
    CloudShadows GetCloudShadows() const;

    // The sky view table of this frame (valid after Draw with a physical sky)
    GLuint GetAtmosphereSkyView() const { return mAtmosphere.GetSkyView(); }

    // The atmosphere tables' light (sunlight of strength 1) to the sky's
    // exposure: the physical sky at noon about as bright as the simple one
    static constexpr float sAtmosphereExposure = 6.1f;

private:
    // The clouds are expensive to work out, but change slowly (the wind,
    // the light, the view shifting as the party walks). They are drawn into
    // a cube texture around the camera, one face per frame, and the sky
    // only looks them up. After a jump (new zone, teleport, time passing
    // quickly, much more or fewer clouds) all faces are redrawn at once.
    // The face below the horizon never holds clouds and is drawn only then.
    static constexpr int sCloudCacheSize = 768;
    static constexpr int sCloudShadowTexels = 512;
    static constexpr float sCloudShadowRegion = 10000.0f; // world units

    void UpdateCloudCache(glm::vec3 cameraPosition, const SkyState& sky);

    ShaderProgramHandle mSkyShader;
    ShaderProgramHandle mCloudShadowShader;
    GLVertexArray mVao;

    // Uniform locations, looked up once
    struct SkyUniforms
    {
        GLuint mInvViewProjection, mCameraPosition, mSunDirection, mBrightness;
        GLuint mBetaRayleigh, mBetaOzone, mBetaMie, mSunAirOffset, mSkyTint;
        GLuint mDuskColor, mDuskStrength, mExoticNight;
        GLuint mSunRadius, mSunColor, mCoronaColor;
        GLuint mCompanionDirection, mCompanionRadius, mCompanionColor;
        GLuint mBodyCount, mBodyDirection, mBodyRadius, mBodyColor, mBodyPhase, mBodyStyle;
        GLuint mSkyAngle, mMoonLight;
        GLuint mCloudCover, mCloudOffset, mCloudScale, mDomeCentre, mDomeRadii;
        GLuint mSkyMode, mCacheFace, mCacheSize, mCloudCache;
        GLuint mPhysicalSky, mAtmosphereTransmittance, mAtmosphereSkyView;
        GLuint mAtmosphereCameraHeight, mAtmosphereExposure;
    } mSkyUniforms;
    AirUniforms mSkyAirUniforms;

    Atmosphere mAtmosphere;

    struct CloudShadowUniforms
    {
        GLuint mRegionOrigin, mRegionSize;
        GLuint mCloudCover, mCloudOffset, mCloudScale, mDomeCentre, mDomeRadii;
    } mCloudShadowUniforms;

    // Cloud cache
    GLTexture mCloudCube;
    GLFramebuffer mCloudCubeFbo;
    std::size_t mNextCloudFace{0};
    bool mCloudCacheValid{false};
    CloudLayer mCachedClouds{};
    glm::vec3 mCachedSun{0.0f};
    glm::vec3 mCachedCameraPosition{0.0f};

    // Cloud shadows
    GLTexture mCloudShadowTexture;
    GLFramebuffer mCloudShadowFbo;
    glm::vec2 mCloudShadowOrigin{0.0f};
    float mCloudShadowStrength{0.0f};
};

}
