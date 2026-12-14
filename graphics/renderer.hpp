#pragma once

#include <array>
#include <vector>
#include <unordered_map>
#include <string>

#include "graphics/meshObject.hpp"
#include "graphics/opengl.hpp"
#include "graphics/framebuffer.hpp"
#include "graphics/frustum.hpp"
#include "graphics/spatialGrid.hpp"
#include "graphics/renderData.hpp"
#include "graphics/shaderProgram.hpp"

#include "bak/types.hpp"

#include <cstdint>
#include <optional>

namespace Graphics {

struct TextRenderable
{
    std::pair<unsigned, unsigned> mObject;
    glm::vec3 mBillboardCenter;
    glm::vec2 mGlyphOffset;
    glm::vec2 mGlyphSize;
    glm::vec4 mColor;
    BAK::EntityIndex mEntityId{0};
};

struct Light
{
    glm::vec3 mDirection;
    glm::vec3 mAmbientColor;
    glm::vec3 mDiffuseColor;
    glm::vec3 mSpecularColor;
    float mFogStrength;
    glm::vec3 mFogColor;
    // Heat shimmer on distant geometry, 0 = none; time in seconds drives it
    float mHeatShimmer{0.0f};
    float mTime{0.0f};
    // Cloud layer (see the cloud block in the shaders) and how strongly its
    // shadows dim the land, 0 = none
    float mCloudCover{0.0f};
    glm::vec2 mCloudOffset{0.0f};
    float mCloudScale{10000.0f};
    // The dome the clouds sit on: centre at ground level and radii (across,
    // up), world units; radii 0 = no clouds
    glm::vec3 mDomeCentre{0.0f};
    glm::vec2 mDomeRadii{0.0f};
    float mCloudShadow{0.0f};
};

struct PickShaderUniforms
{
    GLuint mTexture0;
    GLuint mMVP;
    GLuint mEntityId;
    GLuint mM;
    GLuint mCameraPosition_worldSpace;
};

struct WorldShaderUniforms
{
    GLuint mTexture0;
    GLuint mShadowMap;
    GLuint mFogStrength;
    GLuint mFogColor;
    GLuint mLightDirection;
    GLuint mLightAmbientColor;
    GLuint mLightDiffuseColor;
    GLuint mLightSpecularColor;
    GLuint mLightSpaceMatrix;
    GLuint mCameraPosition_worldspace;
    GLuint mMVP;
    GLuint mM;
    GLuint mV;
    GLuint mUseInstanceColor;
    GLuint mInstanceColor;
    GLuint mHeatShimmer;
    GLuint mTime;
    GLuint mCloudCover;
    GLuint mCloudOffset;
    GLuint mCloudScale;
    GLuint mDomeCentre;
    GLuint mDomeRadii;
    GLuint mCloudShadow;
    GLuint mCloudShadowMap;
    GLuint mCloudShadowOrigin;
    GLuint mCloudShadowSize;
};

struct Text3DShaderUniforms
{
    GLuint mTexture0;
    GLuint mCameraPosition_worldspace;
    GLuint mVP;
    GLuint mColor;
    GLuint mBillboardCenter;
    GLuint mGlyphOffset;
    GLuint mGlyphSize;
};

struct DepthMapShaderUniforms
{
    GLuint mTexture0;
    GLuint mLightSpaceMatrix;
    GLuint mM;
};

// Objects drawn and skipped per pass, for the frame timings window
struct DrawStats
{
    unsigned mDrawn{0};
    unsigned mCulled{0};
};

class Renderer
{
    static constexpr auto sClickDistance = 16000;

    // The heat shimmer moves vertices a little in clip space, and sprites
    // turn towards the camera: cull against a slightly wider view so
    // nothing at the screen edge pops
    static constexpr float sCullMargin = 0.97f;

    template <typename Item>
    static const RenderData& RenderDataFor(const RenderData& fallback, const Item& item)
    {
        if constexpr (requires { item.GetRenderData(); })
            return *item.GetRenderData();
        else
            return fallback;
    }

    // True if the item can be seen through the frustum
    template <typename Item>
    static bool InFrustum(const Frustum& frustum, const RenderData& renderData, const Item& item)
    {
        const auto& model = item.GetModelMatrix();
        const auto offset = item.GetObject().first;
        const auto radius = WorldRadius(
            model,
            RenderDataFor(renderData, item).GetObjectRadius(offset));
        return frustum.IntersectsSphere(glm::vec3{model[3]}, radius);
    }

    static Frustum CullFrustum(const glm::mat4& viewProjection)
    {
        const auto widen = glm::mat4{
            glm::vec4{sCullMargin, 0, 0, 0},
            glm::vec4{0, sCullMargin, 0, 0},
            glm::vec4{0, 0, 1, 0},
            glm::vec4{0, 0, 0, 1}};
        return Frustum::FromMatrix(widen * viewProjection);
    }

    static float DistanceSquared(const glm::vec3& a, const glm::vec3& b)
    {
        const auto d = a - b;
        return glm::dot(d, d);
    }

    // Calls fn for every item that may be in view. With a grid built for
    // these items only the ones in visible cells are visited, otherwise all.
    // Items in cells out of view count as culled.
    template <typename Items, typename Fn>
    void ForEachCandidate(
        const Items& items,
        const RenderData& renderData,
        const SpatialGrid* grid,
        const Frustum& frustum,
        DrawStats& stats,
        Fn&& fn)
    {
        if (grid && grid->IsBuiltFor(items.size(), renderData))
        {
            grid->Query(frustum, mCandidates);
            stats.mCulled += static_cast<unsigned>(items.size() - mCandidates.size());
            for (const auto index : mCandidates)
                fn(items[index]);
        }
        else
        {
            for (const auto& item : items)
                fn(item);
        }
    }
public:
    Renderer(
        float screenWidth,
        float screenHeight,
        glm::ivec4 zoneViewport,
        unsigned depthMapWidth,
        unsigned depthMapHeight,
        int drawDistance = 128000)
    :
        mModelShader{std::invoke([]{
            auto shader = ShaderProgram{
                "directional.vert.glsl",
                "directional.frag.glsl"};
            return shader.Compile();
        })},
        mModelShaderUniforms{
            mModelShader.GetUniformLocation("texture0"),
            mModelShader.GetUniformLocation("shadowMap"),
            mModelShader.GetUniformLocation("fogStrength"),
            mModelShader.GetUniformLocation("fogColor"),
            mModelShader.GetUniformLocation("light.mDirection"),
            mModelShader.GetUniformLocation("light.mAmbientColor"),
            mModelShader.GetUniformLocation("light.mDiffuseColor"),
            mModelShader.GetUniformLocation("light.mSpecularColor"),
            mModelShader.GetUniformLocation("lightSpaceMatrix"),
            mModelShader.GetUniformLocation("cameraPosition_worldspace"),
            mModelShader.GetUniformLocation("MVP"),
            mModelShader.GetUniformLocation("M"),
            mModelShader.GetUniformLocation("V"),
            mModelShader.GetUniformLocation("useInstanceColor"),
            mModelShader.GetUniformLocation("instanceColor"),
            mModelShader.GetUniformLocation("heatShimmer"),
            mModelShader.GetUniformLocation("time"),
            mModelShader.GetUniformLocation("cloudCover"),
            mModelShader.GetUniformLocation("cloudOffset"),
            mModelShader.GetUniformLocation("cloudScale"),
            mModelShader.GetUniformLocation("domeCentre"),
            mModelShader.GetUniformLocation("domeRadii"),
            mModelShader.GetUniformLocation("cloudShadow"),
            mModelShader.GetUniformLocation("cloudShadowMap"),
            mModelShader.GetUniformLocation("cloudShadowOrigin"),
            mModelShader.GetUniformLocation("cloudShadowSize")
        },
        mSpriteShader{std::invoke([]{
            auto shader = ShaderProgram{
                "sprite.vert.glsl",
                "sprite.frag.glsl"};
            return shader.Compile();
        })},
        mSpriteShaderUniforms{
            mSpriteShader.GetUniformLocation("texture0"),
            mSpriteShader.GetUniformLocation("shadowMap"),
            mSpriteShader.GetUniformLocation("fogStrength"),
            mSpriteShader.GetUniformLocation("fogColor"),
            mSpriteShader.GetUniformLocation("light.mDirection"),
            mSpriteShader.GetUniformLocation("light.mAmbientColor"),
            mSpriteShader.GetUniformLocation("light.mDiffuseColor"),
            mSpriteShader.GetUniformLocation("light.mSpecularColor"),
            mSpriteShader.GetUniformLocation("lightSpaceMatrix"),
            mSpriteShader.GetUniformLocation("cameraPosition_worldspace"),
            mSpriteShader.GetUniformLocation("MVP"),
            mSpriteShader.GetUniformLocation("M"),
            mSpriteShader.GetUniformLocation("V"),
            mSpriteShader.GetUniformLocation("useInstanceColor"),
            mSpriteShader.GetUniformLocation("instanceColor"),
            mSpriteShader.GetUniformLocation("heatShimmer"),
            mSpriteShader.GetUniformLocation("time"),
            mSpriteShader.GetUniformLocation("cloudCover"),
            mSpriteShader.GetUniformLocation("cloudOffset"),
            mSpriteShader.GetUniformLocation("cloudScale"),
            mSpriteShader.GetUniformLocation("domeCentre"),
            mSpriteShader.GetUniformLocation("domeRadii"),
            mSpriteShader.GetUniformLocation("cloudShadow"),
            mSpriteShader.GetUniformLocation("cloudShadowMap"),
            mSpriteShader.GetUniformLocation("cloudShadowOrigin"),
            mSpriteShader.GetUniformLocation("cloudShadowSize")
        },
        mPickShader{std::invoke([]{
            auto shader = ShaderProgram{
                "pick.vert.glsl",
                "pick.frag.glsl"};
            return shader.Compile();
        })},
        mPickShaderUniforms{
            mPickShader.GetUniformLocation("texture0"),
            mPickShader.GetUniformLocation("MVP"),
            mPickShader.GetUniformLocation("entityId"),
            0,
            0
        },
        mPickSpriteShader{std::invoke([]{
            auto shader = ShaderProgram{
                "pick.sprite.vert.glsl",
                "pick.sprite.frag.glsl"};
            return shader.Compile();
        })},
        mPickSpriteShaderUniforms{
            mPickSpriteShader.GetUniformLocation("texture0"),
            mPickSpriteShader.GetUniformLocation("MVP"),
            mPickSpriteShader.GetUniformLocation("entityId"),
            mPickSpriteShader.GetUniformLocation("M"),
            mPickSpriteShader.GetUniformLocation("cameraPosition_worldspace")
        },
        mShadowMapShader{std::invoke([]{
            auto shader = ShaderProgram{
                "shadowMap.vert.glsl",
                "shadowMap.frag.glsl"
            };
            return shader.Compile();
        })},
        mShadowMapShaderUniforms{
            mShadowMapShader.GetUniformLocation("texture0"),
            mShadowMapShader.GetUniformLocation("lightSpaceMatrix"),
            mShadowMapShader.GetUniformLocation("M")
        },
        mNormalShader{std::invoke([]{
            auto shader = ShaderProgram{
                "see_norm.vert.glsl",
                "see_norm.geom.glsl",
                "see_norm.frag.glsl"
            };
            return shader.Compile();
        })},
        mText3DShader{std::invoke([]{
            auto shader = ShaderProgram{
                "text3d.vert.glsl",
                "text3d.frag.glsl"};
            return shader.Compile();
        })},
        mText3DShaderUniforms{
            mText3DShader.GetUniformLocation("texture0"),
            mText3DShader.GetUniformLocation("cameraPosition_worldspace"),
            mText3DShader.GetUniformLocation("VP"),
            mText3DShader.GetUniformLocation("uColor"),
            mText3DShader.GetUniformLocation("billboardCenter"),
            mText3DShader.GetUniformLocation("glyphOffset"),
            mText3DShader.GetUniformLocation("glyphSize")
        },
        mPickFB{},
        mPickTexture{GL_TEXTURE_2D},
        mPickDepth{GL_TEXTURE_2D},
        mDrawDistance{drawDistance},
        mDepthMapDims{depthMapWidth, depthMapHeight},
        mDepthFB{},
        mDepthBuffer{GL_TEXTURE_2D},
        mScreenDims{screenWidth, screenHeight},
        mZoneViewport{zoneViewport},
        mSkyShader{std::invoke([]{
            auto shader = ShaderProgram{
                "sky.vert.glsl",
                "sky.frag.glsl"};
            return shader.Compile();
        })},
        mSkyUniforms{}
    {
        glGenVertexArrays(1, &mSkyVAO);

        mPickTexture.MakePickBuffer(screenWidth, screenHeight);
        mPickDepth.MakeDepthBuffer(screenWidth, screenHeight);
        mPickFB.AttachTexture(mPickTexture);
        mPickFB.AttachDepthTexture(mPickDepth, false);

        mHoverPBO.Allocate<glm::vec4>(GL_DYNAMIC_READ);

        mDepthBuffer.MakeShadowDepthBuffer(
            mDepthMapDims.x,
            mDepthMapDims.y);
        mDepthFB.AttachDepthTexture(mDepthBuffer, true);

        // The geometry in BaK is opposite to what GL expects,
        // so cull front is actually culling the back.
        glCullFace(GL_FRONT);
    }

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
        std::vector<SkyBody> mBodies;   // up to 6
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
        float mCloudCover{0.0f};
        glm::vec2 mCloudOffset{0.0f};
        float mCloudScale{10000.0f};
        glm::vec3 mDomeCentre{0.0f};
        glm::vec2 mDomeRadii{0.0f};
    };

    // Sky behind everything. Call after clearing, before the scene.
    template <typename Camera>
    void DrawSky(const Camera& camera, const SkyState& sky)
    {
        mSkyShader.UseProgramGL();
        const auto U = [&](const std::string& name) -> GLuint {
            auto it = mSkyUniforms.find(name);
            if (it == mSkyUniforms.end())
                it = mSkyUniforms.emplace(name, mSkyShader.GetUniformLocation(name)).first;
            return it->second;
        };
        const auto viewProjection = camera.GetProjectionMatrix() * camera.GetViewMatrix();
        mSkyShader.SetUniform(U("invViewProjection"), glm::inverse(viewProjection));
        mSkyShader.SetUniform(U("cameraPosition"), camera.GetNormalisedPosition());
        mSkyShader.SetUniform(U("sunDirection"), sky.mSunDirection);
        mSkyShader.SetUniform(U("brightness"), Float{sky.mBrightness});
        mSkyShader.SetUniform(U("betaRayleigh"), sky.mBetaRayleigh);
        mSkyShader.SetUniform(U("betaOzone"), sky.mBetaOzone);
        mSkyShader.SetUniform(U("betaMie"), sky.mBetaMie);
        mSkyShader.SetUniform(U("sunAirOffset"), Float{sky.mSunAirOffset});
        mSkyShader.SetUniform(U("duskColor"), sky.mDuskColor);
        mSkyShader.SetUniform(U("duskStrength"), Float{sky.mDuskStrength});
        mSkyShader.SetUniform(U("exoticNight"), Float{sky.mExoticNight});
        mSkyShader.SetUniform(U("skyTint"), sky.mTint);
        mSkyShader.SetUniform(U("sunRadius"), Float{sky.mSunRadius});
        mSkyShader.SetUniform(U("sunColor"), sky.mSunColor);
        mSkyShader.SetUniform(U("coronaColor"), sky.mCoronaColor);
        mSkyShader.SetUniform(U("companionDirection"), sky.mCompanionDirection);
        mSkyShader.SetUniform(U("companionRadius"), Float{sky.mCompanionRadius});
        mSkyShader.SetUniform(U("companionColor"), sky.mCompanionColor);
        mSkyShader.SetUniform(U("cloudCover"), Float{sky.mCloudCover});
        mSkyShader.SetUniform(U("cloudOffset"), sky.mCloudOffset);
        mSkyShader.SetUniform(U("cloudScale"), Float{sky.mCloudScale});
        mSkyShader.SetUniform(U("domeCentre"), sky.mDomeCentre);
        mSkyShader.SetUniform(U("domeRadii"), sky.mDomeRadii);
        mSkyShader.SetUniform(U("moonLight"), Float{sky.mMoonLight});
        mSkyShader.SetUniform(U("skyAngle"), Float{sky.mSkyAngle});
        const auto count = std::min<std::size_t>(sky.mBodies.size(), 6);
        mSkyShader.SetUniform(U("bodyCount"), static_cast<int>(count));
        for (std::size_t i = 0; i < count; ++i)
        {
            const auto index = "[" + std::to_string(i) + "]";
            const auto& body = sky.mBodies[i];
            mSkyShader.SetUniform(U("bodyDirection" + index), body.mDirection);
            mSkyShader.SetUniform(U("bodyRadius" + index), Float{body.mRadius});
            mSkyShader.SetUniform(U("bodyColor" + index), body.mColor);
            mSkyShader.SetUniform(U("bodyPhase" + index), Float{body.mPhase});
            mSkyShader.SetUniform(U("bodyStyle" + index), Float{body.mStyle});
        }

        GLboolean depthTest = glIsEnabled(GL_DEPTH_TEST);
        GLboolean blend = glIsEnabled(GL_BLEND);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        // Written as it is: its alpha tells the post effects how open the
        // sky is
        glDisable(GL_BLEND);
        glDepthMask(GL_FALSE);
        glBindVertexArray(mSkyVAO);

        UpdateCloudCache(camera, sky, U);

        mSkyShader.SetUniform(U("skyMode"), 0);
        mSkyShader.SetUniform(U("cloudCache"), static_cast<int>(sCloudCacheUnit));
        glActiveTexture(GL_TEXTURE0 + sCloudCacheUnit);
        glBindTexture(GL_TEXTURE_CUBE_MAP, mCloudCube);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glBindTexture(GL_TEXTURE_CUBE_MAP, 0);
        glActiveTexture(GL_TEXTURE0);

        glBindVertexArray(0);
        glDepthMask(GL_TRUE);
        if (depthTest) glEnable(GL_DEPTH_TEST);
        if (blend) glEnable(GL_BLEND);
    }

    // Cloud shadows: the cloud cover seen from above, for the square of the
    // cloud dome where the sunlight passes on its way to the ground around
    // the camera, drawn into a small texture once per frame. The land and
    // sprites look it up instead of working out the clouds for every
    // pixel (much cheaper in dense forest, where many layers overlap).
    template <typename Camera>
    void UpdateCloudShadows(const Light& light, const Camera& camera)
    {
        mCloudShadowValid = false;
        const auto toSun = -glm::normalize(light.mDirection);
        if (light.mCloudShadow <= 0.0f || light.mCloudCover <= 0.0f
            || light.mDomeRadii.x <= 0.0f || toSun.y < 0.05f)
            return;

        // Where the sunlight reaching the camera passes the dome
        const auto scale = glm::vec3{light.mDomeRadii.x, light.mDomeRadii.y, light.mDomeRadii.x};
        const auto origin = camera.GetNormalisedPosition();
        const auto o = (origin - light.mDomeCentre) / scale;
        const auto d = toSun / scale;
        const auto a = glm::dot(d, d);
        const auto b = glm::dot(o, d);
        const auto c = glm::dot(o, o) - 1.0f;
        const auto disc = b * b - a * c;
        if (disc < 0.0f) return;
        const auto t = (-b + std::sqrt(disc)) / a;
        if (t <= 0.0f) return;
        const auto hit = origin + toSun * t;

        if (mCloudShadowTexture == 0)
        {
            mCloudShadowShader = std::invoke([]{
                auto shader = ShaderProgram{"cloudShadow.vert.glsl", "cloudShadow.frag.glsl"};
                return shader.Compile();
            });
            glGenTextures(1, &mCloudShadowTexture);
            glBindTexture(GL_TEXTURE_2D, mCloudShadowTexture);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, sCloudShadowTexels, sCloudShadowTexels,
                0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glBindTexture(GL_TEXTURE_2D, 0);
            glGenFramebuffers(1, &mCloudShadowFbo);
            glBindFramebuffer(GL_FRAMEBUFFER, mCloudShadowFbo);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D,
                mCloudShadowTexture, 0);
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
        }

        // Snapped to whole texels, so the shadows do not shimmer as the
        // square follows the camera
        const auto texel = sCloudShadowRegion / static_cast<float>(sCloudShadowTexels);
        mCloudShadowOrigin = glm::floor(
            (glm::vec2{hit.x, hit.z} - sCloudShadowRegion * 0.5f) / texel) * texel;

        GLint previousFbo = 0;
        glGetIntegerv(GL_FRAMEBUFFER_BINDING, &previousFbo);
        GLint previousViewport[4];
        glGetIntegerv(GL_VIEWPORT, previousViewport);
        const GLboolean depthTest = glIsEnabled(GL_DEPTH_TEST);
        const GLboolean blend = glIsEnabled(GL_BLEND);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_BLEND);

        glBindFramebuffer(GL_FRAMEBUFFER, mCloudShadowFbo);
        glViewport(0, 0, sCloudShadowTexels, sCloudShadowTexels);
        mCloudShadowShader.UseProgramGL();
        const auto U = [&](const char* name){ return mCloudShadowShader.GetUniformLocation(name); };
        ShaderProgramHandle::SetUniform(U("regionOrigin"), mCloudShadowOrigin);
        ShaderProgramHandle::SetUniform(U("regionSize"), Float{sCloudShadowRegion});
        ShaderProgramHandle::SetUniform(U("cloudCover"), Float{light.mCloudCover});
        ShaderProgramHandle::SetUniform(U("cloudOffset"), light.mCloudOffset);
        ShaderProgramHandle::SetUniform(U("cloudScale"), Float{light.mCloudScale});
        ShaderProgramHandle::SetUniform(U("domeCentre"), light.mDomeCentre);
        ShaderProgramHandle::SetUniform(U("domeRadii"), light.mDomeRadii);
        glBindVertexArray(mSkyVAO);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glBindVertexArray(0);

        glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(previousFbo));
        glViewport(previousViewport[0], previousViewport[1],
            previousViewport[2], previousViewport[3]);
        if (depthTest) glEnable(GL_DEPTH_TEST);
        if (blend) glEnable(GL_BLEND);
        mCloudShadowValid = true;
    }

private:
    static constexpr int sCloudShadowTexels = 512;
    static constexpr float sCloudShadowRegion = 10000.0f; // world units
    static constexpr GLuint sCloudShadowUnit = 5;

    // The clouds are expensive to work out, but change slowly (the wind,
    // the light, the view shifting as the party walks). They are drawn into
    // a cube texture around the camera, one face per frame, and the sky
    // only looks them up. After a jump (new zone, teleport, time passing
    // quickly, much more or fewer clouds) all faces are redrawn at once.
    // The face below the horizon never holds clouds and is drawn only then.
    static constexpr int sCloudCacheSize = 768;
    static constexpr GLuint sCloudCacheUnit = 4;

    template <typename Camera, typename Uniform>
    void UpdateCloudCache(const Camera& camera, const SkyState& sky, const Uniform& U)
    {
        if (mCloudCube == 0)
        {
            glGenTextures(1, &mCloudCube);
            glBindTexture(GL_TEXTURE_CUBE_MAP, mCloudCube);
            for (GLenum face = 0; face < 6; ++face)
            {
                glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + face, 0, GL_RGBA8,
                    sCloudCacheSize, sCloudCacheSize, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
            }
            glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
            glBindTexture(GL_TEXTURE_CUBE_MAP, 0);
            glEnable(GL_TEXTURE_CUBE_MAP_SEAMLESS);
            glGenFramebuffers(1, &mCloudFbo);
        }

        const auto cameraPosition = camera.GetNormalisedPosition();
        const auto sun = glm::normalize(sky.mSunDirection);
        const bool jumped = !mCloudCacheValid
            || sky.mDomeCentre != mCloudDomeCentre
            || sky.mDomeRadii != mCloudDomeRadii
            || std::abs(sky.mCloudCover - mCloudCover) > 0.05f
            || glm::dot(sun, mCloudSun) < 0.9995f
            || glm::length(cameraPosition - mCloudCameraPosition) > 1000.0f;

        // Faces to redraw this frame (the one below the horizon, 3, only
        // on a full redraw)
        static constexpr std::array<int, 5> sAboveFaces{0, 1, 2, 4, 5};
        std::array<int, 6> faces{};
        std::size_t faceCount = 0;
        if (jumped)
        {
            for (int face = 0; face < 6; ++face) faces[faceCount++] = face;
            mCloudCacheValid = true;
            mCloudDomeCentre = sky.mDomeCentre;
            mCloudDomeRadii = sky.mDomeRadii;
            mCloudCover = sky.mCloudCover;
        }
        else
        {
            faces[faceCount++] = sAboveFaces[mNextCloudFace];
            mNextCloudFace = (mNextCloudFace + 1) % sAboveFaces.size();
        }
        // Small drifts are followed face by face
        mCloudSun = sun;
        mCloudCameraPosition = cameraPosition;
        if (!jumped)
        {
            // Keep following slow changes of the cover too
            mCloudCover = sky.mCloudCover;
        }

        GLint previousFbo = 0;
        glGetIntegerv(GL_FRAMEBUFFER_BINDING, &previousFbo);
        GLint previousViewport[4];
        glGetIntegerv(GL_VIEWPORT, previousViewport);

        glBindFramebuffer(GL_FRAMEBUFFER, mCloudFbo);
        glViewport(0, 0, sCloudCacheSize, sCloudCacheSize);
        mSkyShader.SetUniform(U("skyMode"), 1);
        mSkyShader.SetUniform(U("cacheSize"), Float{static_cast<float>(sCloudCacheSize)});
        for (std::size_t i = 0; i < faceCount; ++i)
        {
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                GL_TEXTURE_CUBE_MAP_POSITIVE_X + faces[i], mCloudCube, 0);
            mSkyShader.SetUniform(U("cacheFace"), faces[i]);
            glDrawArrays(GL_TRIANGLES, 0, 3);
        }

        glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(previousFbo));
        glViewport(previousViewport[0], previousViewport[1],
            previousViewport[2], previousViewport[3]);
    }

public:

    template <typename Renderables, typename DynamicRenderables, typename Camera>
    void DrawForPicking(
        const RenderData& renderData,
        const Renderables& renderables,
        const Renderables& sprites,
        const DynamicRenderables& dynamicRenderables,
        const Camera& camera,
        bool cullFaces = false,
        const SpatialGrid* renderableGrid = nullptr,
        const SpatialGrid* spriteGrid = nullptr)
    {
        renderData.Bind(GL_TEXTURE0);

        mPickFB.BindGL();
        glViewport(mZoneViewport.x, mZoneViewport.y, mZoneViewport.z, mZoneViewport.w);

        // Only the pixels around the mouse are ever read back (hover and
        // click), so only those are drawn: the rest of the pass is clipped
        // away before any fragment work.
        if (mPickPosition)
        {
            glEnable(GL_SCISSOR_TEST);
            glScissor(
                static_cast<GLint>(mPickPosition->x) - sPickRadius,
                static_cast<GLint>(mScreenDims.y - mPickPosition->y) - sPickRadius,
                2 * sPickRadius + 1, 2 * sPickRadius + 1);
        }

        glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        auto* shader = &mPickShader;
        auto* uniforms = &mPickShaderUniforms;
        shader->UseProgramGL();

        shader->SetUniform(uniforms->mTexture0, 0);

        const glm::mat4 viewProjection = camera.GetProjectionMatrix() * camera.GetViewMatrix();
        // Culled against the whole view, like the scene: the scissor
        // already limits the pixels drawn
        const auto frustum = CullFrustum(viewProjection);
        const auto cameraPosition = camera.GetPosition();
        constexpr auto clickDistance2 = static_cast<float>(sClickDistance) * static_cast<float>(sClickDistance);

        const auto RenderItem = [&](const auto& item, bool isSprite)
        {
            if (DistanceSquared(cameraPosition, item.GetLocation()) > clickDistance2
                || !InFrustum(frustum, renderData, item))
            {
                mPickStats.mCulled++;
                return;
            }
            mPickStats.mDrawn++;

            const auto [offset, length] = item.GetObject();
            const auto& modelMatrix = item.GetModelMatrix();

            shader->SetUniform(uniforms->mMVP, viewProjection * modelMatrix);
            shader->SetUniform(uniforms->mEntityId, item.GetId().mValue);
            if (isSprite)
            {
                shader->SetUniform(uniforms->mM, modelMatrix);
            }

            glDrawElementsBaseVertex(
                GL_TRIANGLES,
                length,
                GL_UNSIGNED_INT,
                (void*) (offset * sizeof(GLuint)),
                offset
            );
        };

        if (cullFaces) glEnable(GL_CULL_FACE);
        ForEachCandidate(renderables, renderData, renderableGrid, frustum, mPickStats,
            [&](const auto& item){ RenderItem(item, false); });
        if (cullFaces) glDisable(GL_CULL_FACE);

        shader = &mPickSpriteShader;
        uniforms = &mPickSpriteShaderUniforms;
        shader->UseProgramGL();

        shader->SetUniform(uniforms->mEntityId, 0u);
        shader->SetUniform(uniforms->mCameraPosition_worldSpace, camera.GetNormalisedPosition());

        ForEachCandidate(sprites, renderData, spriteGrid, frustum, mPickStats,
            [&](const auto& item){ RenderItem(item, true); });

        const RenderData* bound = &renderData;
        for (const auto& item : dynamicRenderables)
        {
            if (item.GetRenderData() != bound)
            {
                bound = item.GetRenderData();
                bound->Bind(GL_TEXTURE0);
            }
            RenderItem(item, true);
        }

        glDisable(GL_SCISSOR_TEST);
        mPickFB.UnbindGL();
    }

    // Where the mouse is (window coordinates, like clicks): the picking pass
    // only draws a small square around it
    void SetPickPosition(glm::vec2 mousePos)
    {
        mPickPosition = mousePos;
    }

    // Objects drawn and culled since the last call, per pass
    struct FrameStats { DrawStats mShadow; DrawStats mScene; DrawStats mPick; };
    FrameStats TakeStats()
    {
        const auto stats = FrameStats{mShadowStats, mSceneStats, mPickStats};
        mShadowStats = {};
        mSceneStats = {};
        mPickStats = {};
        return stats;
    }

    template <typename Renderables, typename Camera>
    void DrawWithShadow(
        const RenderData& renderData,
        const Renderables& renderables,
        const Light& light,
        const Camera& lightCamera,
        const Camera& camera,
        bool isSprite,
        bool cullFaces = false,
        const SpatialGrid* grid = nullptr)
    {
        renderData.Bind(GL_TEXTURE0);

        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, mDepthBuffer.GetId());

        auto& shader = isSprite ? mSpriteShader : mModelShader;
        auto& uniforms = isSprite ? mSpriteShaderUniforms : mModelShaderUniforms;
        shader.UseProgramGL();

        shader.SetUniform(uniforms.mTexture0, 0);
        shader.SetUniform(uniforms.mShadowMap, 1);

        shader.SetUniform(uniforms.mFogStrength, Float{light.mFogStrength});
        shader.SetUniform(uniforms.mFogColor, light.mFogColor);
        shader.SetUniform(uniforms.mHeatShimmer, Float{light.mHeatShimmer});
        shader.SetUniform(uniforms.mTime, Float{light.mTime});
        shader.SetUniform(uniforms.mCloudCover, Float{light.mCloudCover});
        shader.SetUniform(uniforms.mCloudOffset, light.mCloudOffset);
        shader.SetUniform(uniforms.mCloudScale, Float{light.mCloudScale});
        shader.SetUniform(uniforms.mDomeCentre, light.mDomeCentre);
        shader.SetUniform(uniforms.mDomeRadii, light.mDomeRadii);
        shader.SetUniform(uniforms.mCloudShadow,
            Float{mCloudShadowValid ? light.mCloudShadow : 0.0f});
        shader.SetUniform(uniforms.mCloudShadowMap, static_cast<int>(sCloudShadowUnit));
        shader.SetUniform(uniforms.mCloudShadowOrigin, mCloudShadowOrigin);
        shader.SetUniform(uniforms.mCloudShadowSize, Float{sCloudShadowRegion});
        glActiveTexture(GL_TEXTURE0 + sCloudShadowUnit);
        glBindTexture(GL_TEXTURE_2D, mCloudShadowTexture);
        glActiveTexture(GL_TEXTURE0);

        shader.SetUniform(uniforms.mLightDirection, light.mDirection);
        shader.SetUniform(uniforms.mLightAmbientColor, light.mAmbientColor);
        shader.SetUniform(uniforms.mLightDiffuseColor, light.mDiffuseColor);
        shader.SetUniform(uniforms.mLightSpecularColor, light.mSpecularColor);

        shader.SetUniform(
            uniforms.mLightSpaceMatrix,
            lightCamera.GetProjectionMatrix() * lightCamera.GetViewMatrix());

        shader.SetUniform(uniforms.mCameraPosition_worldspace, camera.GetNormalisedPosition());

        const auto& viewMatrix = camera.GetViewMatrix();
        const glm::mat4 viewProjection = camera.GetProjectionMatrix() * viewMatrix;
        // The same for every object: set once per pass, not per object
        shader.SetUniform(uniforms.mV, viewMatrix);

        const auto frustum = CullFrustum(viewProjection);
        const auto cameraPosition = camera.GetPosition();
        const auto drawDistance2 = static_cast<float>(mDrawDistance) * static_cast<float>(mDrawDistance);

        // Uniforms keep their value in a program, so only send changes
        shader.SetUniform(uniforms.mUseInstanceColor, 0);
        bool usingInstanceColor = false;

        if (cullFaces) glEnable(GL_CULL_FACE);
        // Sprites' smoothed outlines become partial coverage of the
        // multisampled pixels (see sprite.frag.glsl)
        if (isSprite)
        {
            glEnable(GL_SAMPLE_ALPHA_TO_COVERAGE);
            glEnable(GL_SAMPLE_ALPHA_TO_ONE);
        }

        ForEachCandidate(renderables, renderData, grid, frustum, mSceneStats, [&](const auto& item)
        {
            if (!item.GetVisible()) return;
            if (DistanceSquared(cameraPosition, item.GetLocation()) > drawDistance2
                || !InFrustum(frustum, renderData, item))
            {
                mSceneStats.mCulled++;
                return;
            }
            mSceneStats.mDrawn++;

            const auto [offset, length] = item.GetObject();
            const auto& modelMatrix = item.GetModelMatrix();

            shader.SetUniform(uniforms.mMVP, viewProjection * modelMatrix);
            shader.SetUniform(uniforms.mM, modelMatrix);

            const auto instanceColor = item.GetInstanceColor();
            if (instanceColor.has_value() != usingInstanceColor)
            {
                usingInstanceColor = instanceColor.has_value();
                shader.SetUniform(uniforms.mUseInstanceColor, usingInstanceColor ? 1 : 0);
            }
            if (instanceColor)
                shader.SetUniform(uniforms.mInstanceColor, *instanceColor);

            glDrawElementsBaseVertex(
                GL_TRIANGLES,
                length,
                GL_UNSIGNED_INT,
                (void*) (offset * sizeof(GLuint)),
                offset
            );
        });

        if (cullFaces) glDisable(GL_CULL_FACE);
        if (isSprite)
        {
            glDisable(GL_SAMPLE_ALPHA_TO_COVERAGE);
            glDisable(GL_SAMPLE_ALPHA_TO_ONE);
        }
    }

    unsigned GetClickedEntity(glm::vec2 click)
    {
        mPickFB.BindGL();
        glReadBuffer(GL_COLOR_ATTACHMENT0);
        glm::vec4 data{};
        auto newClick = click;
        newClick.y = mScreenDims.y - click.y;
        glReadPixels(newClick.x, newClick.y, 1, 1, GL_RGBA, GL_FLOAT, &data);
        mPickFB.UnbindGL();
        return DecodeEntityId(data);
    }

    std::optional<std::uint32_t> GetHoveredEntity()
    {
        CheckHover();
        return mHoveredEntity;
    }

    void StartPickReadback(glm::vec2 mousePos)
    {
        mPickFB.BindGL();
        glReadBuffer(GL_COLOR_ATTACHMENT0);
        mHoverPBO.BindGL();
        glReadPixels(
            mousePos.x, mScreenDims.y - mousePos.y,
            1, 1, GL_RGBA, GL_FLOAT, nullptr);
        mHoverPBO.UnbindGL();
        mPickFB.UnbindGL();

        mPickReadbackIssued = true;
    }

    void SetDrawDistance(int drawDistance)
    {
        mDrawDistance = drawDistance;
    }

    void BeginDepthMapDraw()
    {
        mDepthFB.BindGL();
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glViewport(0, 0, mDepthMapDims.x, mDepthMapDims.y);
    }

    void EndDepthMapDraw()
    {
        mDepthFB.UnbindGL();
    }

    template <typename Renderables, typename Camera>
    void DrawDepthMap(
        const RenderData& renderData,
        const Renderables& renderables,
        const Camera& lightCamera,
        const SpatialGrid* grid = nullptr)
    {
        renderData.Bind(GL_TEXTURE0);

        auto& shader = mShadowMapShader;

        shader.UseProgramGL();

        shader.SetUniform(mShadowMapShaderUniforms.mTexture0, 0);
        const glm::mat4 lightSpaceMatrix = lightCamera.GetProjectionMatrix() * lightCamera.GetViewMatrix();
        shader.SetUniform(mShadowMapShaderUniforms.mLightSpaceMatrix, lightSpaceMatrix);

        // Anything outside the light's box would be clipped by the GPU
        // anyway, so it can be skipped before it is sent
        const auto frustum = Frustum::FromMatrix(lightSpaceMatrix);
        const auto lightPosition = lightCamera.GetPosition();
        const auto drawDistance2 = static_cast<float>(mDrawDistance) * static_cast<float>(mDrawDistance);

        ForEachCandidate(renderables, renderData, grid, frustum, mShadowStats, [&](const auto& item)
        {
            if (!item.GetVisible()) return;
            if (DistanceSquared(lightPosition, item.GetLocation()) > drawDistance2
                || !InFrustum(frustum, renderData, item))
            {
                mShadowStats.mCulled++;
                return;
            }
            mShadowStats.mDrawn++;

            const auto [offset, length] = item.GetObject();
            const auto& modelMatrix = item.GetModelMatrix();

            shader.SetUniform(mShadowMapShaderUniforms.mM, modelMatrix);

            glDrawElementsBaseVertex(
                GL_TRIANGLES,
                length,
                GL_UNSIGNED_INT,
                (void*) (offset * sizeof(GLuint)),
                offset
            );
        });
    }

    template <typename Camera>
    void DrawText3D(
        const RenderData& renderData,
        const std::vector<TextRenderable>& renderables,
        const Camera& camera)
    {
        renderData.Bind(GL_TEXTURE0);

        mText3DShader.UseProgramGL();

        mText3DShader.SetUniform(mText3DShaderUniforms.mTexture0, 0);
        mText3DShader.SetUniform(
            mText3DShaderUniforms.mCameraPosition_worldspace,
            camera.GetNormalisedPosition());

        const glm::mat4 VP = camera.GetProjectionMatrix() * camera.GetViewMatrix();
        mText3DShader.SetUniform(mText3DShaderUniforms.mVP, VP);

        glDisable(GL_DEPTH_TEST);
        glDepthMask(GL_FALSE);

        for (const auto& item : renderables)
        {
            mText3DShader.SetUniform(mText3DShaderUniforms.mColor, item.mColor);
            mText3DShader.SetUniform(mText3DShaderUniforms.mBillboardCenter, item.mBillboardCenter);
            mText3DShader.SetUniform(mText3DShaderUniforms.mGlyphOffset, item.mGlyphOffset);
            mText3DShader.SetUniform(mText3DShaderUniforms.mGlyphSize, item.mGlyphSize);

            const auto [offset, length] = item.mObject;
            glDrawElementsBaseVertex(
                GL_TRIANGLES,
                length,
                GL_UNSIGNED_INT,
                (void*)(offset * sizeof(GLuint)),
                offset);
        }

        glDepthMask(GL_TRUE);
        glEnable(GL_DEPTH_TEST);
    }

private:
    static unsigned DecodeEntityId(const glm::vec4& data)
    {
        return static_cast<unsigned>(data.r)
            | (static_cast<unsigned>(data.g) << 8)
            | (static_cast<unsigned>(data.b) << 16)
            | (static_cast<unsigned>(data.a) << 24);
    }

    void CheckHover()
    {
        if (!mPickReadbackIssued)
        {
            mHoveredEntity.reset();
            return;
        }

        mHoverPBO.BindGL();

        if (void* data = mHoverPBO.Map(GL_READ_ONLY))
        {
            glm::vec4 result;
            std::memcpy(&result, data, sizeof(result));
            mHoverPBO.Unmap();
            mHoveredEntity = DecodeEntityId(result);
        }
        else
        {
            mHoveredEntity.reset();
        }

        mHoverPBO.UnbindGL();
    }

    ShaderProgramHandle mModelShader;
    WorldShaderUniforms mModelShaderUniforms;
    ShaderProgramHandle mSpriteShader;
    WorldShaderUniforms mSpriteShaderUniforms;
    ShaderProgramHandle mPickShader;
    PickShaderUniforms mPickShaderUniforms;
    ShaderProgramHandle mPickSpriteShader;
    PickShaderUniforms mPickSpriteShaderUniforms;
    ShaderProgramHandle mShadowMapShader;
    DepthMapShaderUniforms mShadowMapShaderUniforms;
    ShaderProgramHandle mNormalShader;
    ShaderProgramHandle mText3DShader;
    Text3DShaderUniforms mText3DShaderUniforms;

    FrameBuffer mPickFB;
    std::optional<glm::vec2> mPickPosition{};
    static constexpr int sPickRadius = 16;
    TextureBuffer mPickTexture;
    TextureBuffer mPickDepth;
    PixelPackBuffer mHoverPBO{};
    std::optional<std::uint32_t> mHoveredEntity{};
    bool mPickReadbackIssued{false};
    int mDrawDistance;
    DrawStats mShadowStats{};
    DrawStats mSceneStats{};
    DrawStats mPickStats{};
    std::vector<std::uint32_t> mCandidates{};
    glm::uvec2 mDepthMapDims;
    FrameBuffer mDepthFB;
    TextureBuffer mDepthBuffer;
    glm::vec2 mScreenDims;
    glm::ivec4 mZoneViewport;
    ShaderProgramHandle mSkyShader;
    std::unordered_map<std::string, GLuint> mSkyUniforms;
    GLuint mSkyVAO{0};
    // Cloud cache (see UpdateCloudCache)
    GLuint mCloudCube{0};
    GLuint mCloudFbo{0};
    std::size_t mNextCloudFace{0};
    bool mCloudCacheValid{false};
    glm::vec3 mCloudDomeCentre{0.0f};
    glm::vec2 mCloudDomeRadii{0.0f};
    float mCloudCover{0.0f};
    glm::vec3 mCloudSun{0.0f};
    glm::vec3 mCloudCameraPosition{0.0f};
    // Cloud shadows (see UpdateCloudShadows)
    ShaderProgramHandle mCloudShadowShader{0};
    GLuint mCloudShadowTexture{0};
    GLuint mCloudShadowFbo{0};
    glm::vec2 mCloudShadowOrigin{0.0f};
    bool mCloudShadowValid{false};
};

}
