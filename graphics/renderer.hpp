#pragma once

#include <array>
#include <cstring>
#include <vector>

#include "graphics/meshObject.hpp"
#include "graphics/modelOverrides.hpp"
#include "graphics/opengl.hpp"
#include "graphics/framebuffer.hpp"
#include "graphics/glResources.hpp"
#include "graphics/waterNoise.hpp"
#include "graphics/frustum.hpp"
#include "graphics/spatialGrid.hpp"
#include "graphics/renderData.hpp"
#include "graphics/shaderProgram.hpp"
#include "graphics/skyRenderer.hpp"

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

// Where the zone's water is sea or river, how deep and which way it
// flows (Game::WaterSurvey::Field), for the faces with the water texture
struct WaterField
{
    GLuint mTexture{0};
    // Foam where waterfalls come down (R8, same grid)
    GLuint mFoamTexture{0};
    // Game units: the grid's corner and its extent
    glm::vec2 mOrigin{};
    glm::vec2 mSize{1.0f};
    // The texture layer of the water faces, and of the waterfalls'
    float mLayer{-1000.0f};
    float mFallLayer{-1000.0f};
    // 0 off, 1 depth and sea, 2 flow
    int mDebug{0};
    // Whether open sea lies beyond the edge of the world
    bool mHasOcean{false};
    // 1 the water moves, 0 it stands still (map view)
    float mMotion{1.0f};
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
    // The clouds, and how strongly their shadows dim the land, 0 = none
    CloudLayer mClouds{};
    float mCloudShadow{0.0f};
    // Snow on the 3D models' upward surfaces (winter zones), 0 to 1
    float mSnow{0.0f};
    // Distance haze from the physically based atmosphere (Realistic Sky)
    // instead of mFogColor by mFogStrength: the air, km of air per world
    // unit, 1 by day (at night the haze turns to mFogColor), and the sun's
    // true direction (towards it). Needs the sky drawn with a physical sky
    // this frame (its sky view table).
    bool mPhysicalAir{false};
    AtmosphereParams mAir{};
    glm::vec3 mAirSunDirection{0.0f, 1.0f, 0.0f};
    float mAirKmPerUnit{0.0f};
    float mAirDay{1.0f};
    WaterField mWater{};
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
    GLuint mDomeCentre;
    GLuint mDomeRadii;
    GLuint mCloudShadow;
    GLuint mCloudShadowMap;
    GLuint mCloudShadowOrigin;
    GLuint mCloudShadowSize;
    GLuint mWaterField;
    GLuint mWaterFoam;
    GLuint mWaterNoise;
    GLuint mWaterFieldOrigin;
    GLuint mWaterFieldSize;
    GLuint mWaterLayer;
    GLuint mWaterfallLayer;
    GLuint mWaterActive;
    GLuint mWaterHasOcean;
    GLuint mWaterMotion;
    GLuint mWaterDebug;
    GLuint mPhysicalAir;
    GLuint mAirKmPerUnit;
    GLuint mAirDay;
    GLuint mAtmosphereSkyView;
    GLuint mAtmosphereExposure;
    GLuint mAtmosphereCameraHeight;
    GLuint mHazeCameraPosition;
    GLuint mHazeSunDirection;
    AirUniforms mAir;

    static WorldShaderUniforms For(const ShaderProgramHandle& shader)
    {
        const auto U = [&](const char* name){ return shader.GetUniformLocation(name); };
        return WorldShaderUniforms{
            .mTexture0 = U("texture0"),
            .mShadowMap = U("shadowMap"),
            .mFogStrength = U("fogStrength"),
            .mFogColor = U("fogColor"),
            .mLightDirection = U("light.mDirection"),
            .mLightAmbientColor = U("light.mAmbientColor"),
            .mLightDiffuseColor = U("light.mDiffuseColor"),
            .mLightSpecularColor = U("light.mSpecularColor"),
            .mLightSpaceMatrix = U("lightSpaceMatrix"),
            .mCameraPosition_worldspace = U("cameraPosition_worldspace"),
            .mMVP = U("MVP"),
            .mM = U("M"),
            .mV = U("V"),
            .mUseInstanceColor = U("useInstanceColor"),
            .mInstanceColor = U("instanceColor"),
            .mHeatShimmer = U("heatShimmer"),
            .mTime = U("time"),
            .mDomeCentre = U("domeCentre"),
            .mDomeRadii = U("domeRadii"),
            .mCloudShadow = U("cloudShadow"),
            .mCloudShadowMap = U("cloudShadowMap"),
            .mCloudShadowOrigin = U("cloudShadowOrigin"),
            .mCloudShadowSize = U("cloudShadowSize"),
            .mWaterField = U("waterField"),
            .mWaterFoam = U("waterFoam"),
            .mWaterNoise = U("waterNoise"),
            .mWaterFieldOrigin = U("waterFieldOrigin"),
            .mWaterFieldSize = U("waterFieldSize"),
            .mWaterLayer = U("waterLayer"),
            .mWaterfallLayer = U("waterfallLayer"),
            .mWaterActive = U("waterActive"),
            .mWaterHasOcean = U("waterHasOcean"),
            .mWaterMotion = U("waterMotion"),
            .mWaterDebug = U("waterDebug"),
            .mPhysicalAir = U("physicalAir"),
            .mAirKmPerUnit = U("airKmPerUnit"),
            .mAirDay = U("airDay"),
            .mAtmosphereSkyView = U("atmosphereSkyView"),
            .mAtmosphereExposure = U("atmosphereExposure"),
            .mAtmosphereCameraHeight = U("atmosphereCameraHeight"),
            .mHazeCameraPosition = U("hazeCameraPosition"),
            .mHazeSunDirection = U("hazeSunDirection"),
            .mAir = AirUniforms::For(shader)};
    }
};

// Extra uniforms of the 3D model shaders (model.*.glsl, shadowModel.*.glsl)
struct ModelShaderUniforms
{
    GLuint mVP;
    GLuint mLightSpaceMatrix;
    GLuint mModelTexture;
    GLuint mUseTexture;
    GLuint mBaseColor;
    GLuint mBaseAlpha;
    GLuint mAlphaCutoff;
    GLuint mSnow;
    GLuint mWorldOrigin;

    static ModelShaderUniforms For(const ShaderProgramHandle& shader)
    {
        const auto U = [&](const char* name){ return shader.GetUniformLocation(name); };
        return ModelShaderUniforms{
            .mVP = U("VP"),
            .mLightSpaceMatrix = U("lightSpaceMatrix"),
            .mModelTexture = U("modelTexture"),
            .mUseTexture = U("useTexture"),
            .mBaseColor = U("baseColor"),
            .mBaseAlpha = U("baseAlpha"),
            .mAlphaCutoff = U("alphaCutoff"),
            .mSnow = U("snow"),
            .mWorldOrigin = U("worldOrigin")};
    }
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
    GLuint mNoShadowLayers;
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
        mModelShaderUniforms{WorldShaderUniforms::For(mModelShader)},
        mSpriteShader{std::invoke([]{
            auto shader = ShaderProgram{
                "sprite.vert.glsl",
                "sprite.frag.glsl"};
            return shader.Compile();
        })},
        mSpriteShaderUniforms{WorldShaderUniforms::For(mSpriteShader)},
        mOceanShader{std::invoke([]{
            auto shader = ShaderProgram{"ocean.vert.glsl", "ocean.frag.glsl"};
            return shader.Compile();
        })},
        mOceanShaderUniforms{WorldShaderUniforms::For(mOceanShader)},
        mOceanViewProjection{mOceanShader.GetUniformLocation("oceanViewProjection")},
        mOceanCentre{mOceanShader.GetUniformLocation("oceanCentre")},
        mOceanExtent{mOceanShader.GetUniformLocation("oceanExtent")},
        mOceanVertices{GLVertexArray::Create()},
        mOceanCorners{GLBufferObject::Create()},
        mOceanIndices{GLBufferObject::Create()},
        mModel3DShader{std::invoke([]{
            auto shader = ShaderProgram{"model.vert.glsl", "model.frag.glsl"};
            return shader.Compile();
        })},
        mModel3DWorld{WorldShaderUniforms::For(mModel3DShader)},
        mModel3DUniforms{ModelShaderUniforms::For(mModel3DShader)},
        mShadowModel3DShader{std::invoke([]{
            auto shader = ShaderProgram{"shadowModel.vert.glsl", "shadowModel.frag.glsl"};
            return shader.Compile();
        })},
        mShadowModel3DUniforms{ModelShaderUniforms::For(mShadowModel3DShader)},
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
            mShadowMapShader.GetUniformLocation("M"),
            mShadowMapShader.GetUniformLocation("noShadowLayers")
        },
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
        mSky{}
    {
        MakeOceanGrid();
        MakeWaterNoise();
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

    // Sky behind everything. Call after clearing, before the scene.
    template <typename Camera>
    void DrawSky(const Camera& camera, const SkyState& sky)
    {
        mSky.Draw(
            camera.GetProjectionMatrix() * camera.GetViewMatrix(),
            camera.GetNormalisedPosition(),
            sky);
    }

    // Cloud shadows for this frame (see SkyRenderer::UpdateCloudShadows);
    // before the scene
    template <typename Camera>
    void UpdateCloudShadows(const Light& light, const Camera& camera)
    {
        mSky.UpdateCloudShadows(
            light.mDirection,
            light.mClouds,
            light.mCloudShadow,
            camera.GetNormalisedPosition());
    }

    // The water's noise (repeating, mipmapped so far water does not shimmer)
    void MakeWaterNoise()
    {
        constexpr unsigned size = 256;
        const auto texels = WaterNoiseTexels(size, 64);
        mWaterNoise = GLTexture::Create();
        glBindTexture(GL_TEXTURE_2D, mWaterNoise.Get());
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, size, size, 0, GL_RGBA, GL_UNSIGNED_BYTE, texels.data());
        glGenerateMipmap(GL_TEXTURE_2D);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glBindTexture(GL_TEXTURE_2D, 0);
    }

    // The water's and the waterfalls' texture layers, which cast no shadow
    void SetWaterLayers(const WaterField& water)
    {
        mWaterLayers = glm::vec2{water.mLayer, water.mFallLayer};
    }

    // The open sea's grid: evenly spaced from -1 to 1 (the vertex shader
    // draws it closer together near the camera). Its points are vertex
    // data at attribute 0: drawing without any vertex data draws nothing on
    // some Mac drivers.
    void MakeOceanGrid()
    {
        std::vector<float> points{};
        for (unsigned j = 0; j < sOceanLines; j++)
        {
            for (unsigned i = 0; i < sOceanLines; i++)
            {
                points.emplace_back(2.0f * i / (sOceanLines - 1) - 1.0f);
                points.emplace_back(2.0f * j / (sOceanLines - 1) - 1.0f);
            }
        }
        std::vector<GLuint> indices{};
        for (unsigned j = 0; j + 1 < sOceanLines; j++)
        {
            for (unsigned i = 0; i + 1 < sOceanLines; i++)
            {
                const GLuint a = j * sOceanLines + i;
                const GLuint b = a + 1;
                const GLuint c = a + sOceanLines;
                const GLuint d = c + 1;
                indices.insert(indices.end(), {a, b, d, a, d, c});
            }
        }
        glBindVertexArray(mOceanVertices.Get());
        glBindBuffer(GL_ARRAY_BUFFER, mOceanCorners.Get());
        glBufferData(GL_ARRAY_BUFFER, points.size() * sizeof(float), points.data(), GL_STATIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), nullptr);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, mOceanIndices.Get());
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(GLuint), indices.data(), GL_STATIC_DRAW);
        glBindVertexArray(0);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
    }

    // The open sea beyond the edge of the world, at sea level around the
    // camera; behind the world's own faces where they overlap
    template <typename Camera>
    void DrawOcean(const Light& light, const Camera& lightCamera, const Camera& camera)
    {
        if (light.mWater.mTexture == 0 || !light.mWater.mHasOcean) return;
        mOceanShader.UseProgramGL();
        SetWorldUniforms(mOceanShader, mOceanShaderUniforms, light, lightCamera, camera);
        mOceanShader.SetUniform(mOceanViewProjection,
            camera.GetProjectionMatrix() * camera.GetViewMatrix());
        // (world units: GetPosition is in game units)
        const auto position = camera.GetNormalisedPosition();
        mOceanShader.SetUniform(mOceanCentre, glm::vec2{position.x, position.z});
        mOceanShader.SetUniform(mOceanExtent, Float{sOceanExtent});

        const bool culling = glIsEnabled(GL_CULL_FACE);
        glDisable(GL_CULL_FACE);
        glEnable(GL_POLYGON_OFFSET_FILL);
        glPolygonOffset(1.0f, 4.0f);
        glBindVertexArray(mOceanVertices.Get());
        glDrawElements(GL_TRIANGLES, (sOceanLines - 1) * (sOceanLines - 1) * 6, GL_UNSIGNED_INT, nullptr);
        glBindVertexArray(0);
        glDisable(GL_POLYGON_OFFSET_FILL);
        if (culling) glEnable(GL_CULL_FACE);
    }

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

    // Sprites drawn as 3D models: their instances are collected during the
    // sprite passes (same culling) and drawn at the end of the pass
    void SetModelOverrides(ModelOverrides* overrides)
    {
        mModelOverrides = overrides;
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

        auto& shader = isSprite ? mSpriteShader : mModelShader;
        auto& uniforms = isSprite ? mSpriteShaderUniforms : mModelShaderUniforms;
        shader.UseProgramGL();
        SetWorldUniforms(shader, uniforms, light, lightCamera, camera);

        const glm::mat4 viewProjection = camera.GetProjectionMatrix() * camera.GetViewMatrix();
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

            if (mModelOverrides && mModelOverrides->Replaces(&renderData, offset))
            {
                mModelOverrides->AddInstance(offset, modelMatrix);
                return;
            }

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
        // Replaced objects of this pass (sprites: with alpha to coverage)
        DrawModelInstances(light, lightCamera, camera);
        if (isSprite)
        {
            glDisable(GL_SAMPLE_ALPHA_TO_COVERAGE);
            glDisable(GL_SAMPLE_ALPHA_TO_ONE);
        }
    }

private:
    // Light, shadows, clouds, fog and camera for the land, sprite and model
    // shaders (the shader is in use); the shadow map is bound to unit 1
    template <typename Camera>
    void SetWorldUniforms(
        const ShaderProgramHandle& shader,
        const WorldShaderUniforms& uniforms,
        const Light& light,
        const Camera& lightCamera,
        const Camera& camera)
    {
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, mDepthBuffer.GetId());

        shader.SetUniform(uniforms.mTexture0, 0);
        shader.SetUniform(uniforms.mShadowMap, 1);

        shader.SetUniform(uniforms.mFogStrength, Float{light.mFogStrength});
        shader.SetUniform(uniforms.mFogColor, light.mFogColor);
        shader.SetUniform(uniforms.mHeatShimmer, Float{light.mHeatShimmer});
        shader.SetUniform(uniforms.mTime, Float{light.mTime});
        const auto cloudShadows = mSky.GetCloudShadows();
        shader.SetUniform(uniforms.mDomeCentre, light.mClouds.mDomeCentre);
        shader.SetUniform(uniforms.mDomeRadii, light.mClouds.mDomeRadii);
        shader.SetUniform(uniforms.mCloudShadow, Float{cloudShadows.mStrength});
        shader.SetUniform(uniforms.mCloudShadowMap, static_cast<int>(SkyRenderer::sCloudShadowUnit));
        shader.SetUniform(uniforms.mCloudShadowOrigin, cloudShadows.mOrigin);
        shader.SetUniform(uniforms.mCloudShadowSize, Float{cloudShadows.mSize});
        glActiveTexture(GL_TEXTURE0 + SkyRenderer::sCloudShadowUnit);
        glBindTexture(GL_TEXTURE_2D, cloudShadows.mTexture);
        glActiveTexture(GL_TEXTURE0);

        // The water field (unit 3)
        shader.SetUniform(uniforms.mWaterField, static_cast<int>(sWaterFieldUnit));
        shader.SetUniform(uniforms.mWaterFieldOrigin, light.mWater.mOrigin);
        shader.SetUniform(uniforms.mWaterFieldSize, light.mWater.mSize);
        shader.SetUniform(uniforms.mWaterLayer, Float{light.mWater.mLayer});
        shader.SetUniform(uniforms.mWaterfallLayer, Float{light.mWater.mFallLayer});
        shader.SetUniform(uniforms.mWaterDebug, light.mWater.mDebug);
        shader.SetUniform(uniforms.mWaterActive, light.mWater.mTexture != 0 ? 1 : 0);
        shader.SetUniform(uniforms.mWaterHasOcean, light.mWater.mHasOcean ? 1 : 0);
        shader.SetUniform(uniforms.mWaterMotion, Float{light.mWater.mMotion});
        glActiveTexture(GL_TEXTURE0 + sWaterFieldUnit);
        glBindTexture(GL_TEXTURE_2D, light.mWater.mTexture);
        shader.SetUniform(uniforms.mWaterFoam, static_cast<int>(sWaterFoamUnit));
        glActiveTexture(GL_TEXTURE0 + sWaterFoamUnit);
        glBindTexture(GL_TEXTURE_2D, light.mWater.mFoamTexture);
        shader.SetUniform(uniforms.mWaterNoise, static_cast<int>(sWaterNoiseUnit));
        glActiveTexture(GL_TEXTURE0 + sWaterNoiseUnit);
        glBindTexture(GL_TEXTURE_2D, mWaterNoise.Get());
        glActiveTexture(GL_TEXTURE0);

        // Distance haze: physical (the sky view table, unit 7) or simple
        shader.SetUniform(uniforms.mPhysicalAir, light.mPhysicalAir ? 1 : 0);
        if (light.mPhysicalAir)
        {
            uniforms.mAir.Set(light.mAir);
            shader.SetUniform(uniforms.mAirKmPerUnit, Float{light.mAirKmPerUnit});
            shader.SetUniform(uniforms.mAirDay, Float{light.mAirDay});
            shader.SetUniform(uniforms.mAtmosphereSkyView, static_cast<int>(Atmosphere::sSkyViewUnit));
            shader.SetUniform(uniforms.mAtmosphereExposure, Float{SkyRenderer::sAtmosphereExposure});
            shader.SetUniform(uniforms.mAtmosphereCameraHeight, Float{Atmosphere::sCameraHeight});
            shader.SetUniform(uniforms.mHazeCameraPosition, camera.GetNormalisedPosition());
            shader.SetUniform(uniforms.mHazeSunDirection, light.mAirSunDirection);
            glActiveTexture(GL_TEXTURE0 + Atmosphere::sSkyViewUnit);
            glBindTexture(GL_TEXTURE_2D, mSky.GetAtmosphereSkyView());
            glActiveTexture(GL_TEXTURE0);
        }

        shader.SetUniform(uniforms.mLightDirection, light.mDirection);
        shader.SetUniform(uniforms.mLightAmbientColor, light.mAmbientColor);
        shader.SetUniform(uniforms.mLightDiffuseColor, light.mDiffuseColor);
        shader.SetUniform(uniforms.mLightSpecularColor, light.mSpecularColor);
        shader.SetUniform(
            uniforms.mLightSpaceMatrix,
            lightCamera.GetProjectionMatrix() * lightCamera.GetViewMatrix());
        shader.SetUniform(uniforms.mCameraPosition_worldspace, camera.GetNormalisedPosition());
        // The same for every object: set once per pass, not per object
        shader.SetUniform(uniforms.mV, camera.GetViewMatrix());
    }

    // The 3D models collected in this scene pass (alpha to coverage is on
    // in the sprite pass)
    template <typename Camera>
    void DrawModelInstances(const Light& light, const Camera& lightCamera, const Camera& camera)
    {
        if (mModelOverrides == nullptr || !mModelOverrides->HasInstances()) return;
        mModel3DShader.UseProgramGL();
        SetWorldUniforms(mModel3DShader, mModel3DWorld, light, lightCamera, camera);
        const auto& u = mModel3DUniforms;
        // Relative to the camera (see ModelOverrides::RelativeTo)
        const auto origin = camera.GetNormalisedPosition();
        ShaderProgramHandle::SetUniform(u.mVP, ModelOverrides::RelativeTo(
            camera.GetProjectionMatrix() * camera.GetViewMatrix(), origin));
        ShaderProgramHandle::SetUniform(mModel3DWorld.mV,
            ModelOverrides::RelativeTo(camera.GetViewMatrix(), origin));
        ShaderProgramHandle::SetUniform(u.mLightSpaceMatrix, ModelOverrides::RelativeTo(
            lightCamera.GetProjectionMatrix() * lightCamera.GetViewMatrix(), origin));
        ShaderProgramHandle::SetUniform(u.mWorldOrigin, origin);
        ShaderProgramHandle::SetUniform(u.mSnow, Float{light.mSnow});
        ShaderProgramHandle::SetUniform(u.mModelTexture, static_cast<int>(sModelTextureUnit));
        // Leaves are seen from both sides
        const auto cull = ScopedCapability{GL_CULL_FACE, false};
        mModelOverrides->DrawInstances(origin, [&](const Model3D& model)
        {
            for (const auto& primitive : model.GetPrimitives())
            {
                BindModelTexture(primitive, u);
                ShaderProgramHandle::SetUniform(u.mBaseColor, primitive.mBaseColor);
                ShaderProgramHandle::SetUniform(u.mAlphaCutoff, Float{primitive.mAlphaCutoff});
                glBindVertexArray(primitive.mVao.Get());
                glDrawElementsInstanced(GL_TRIANGLES, primitive.mIndexCount, GL_UNSIGNED_INT,
                    nullptr, model.GetInstanceCount());
            }
        });
        glBindVertexArray(0);
        glActiveTexture(GL_TEXTURE0);
    }

    // The 3D models collected in this shadow pass
    // origin: the light camera's position (see ModelOverrides::RelativeTo)
    void DrawModelShadows(const glm::mat4& lightSpaceMatrix, glm::vec3 origin)
    {
        if (mModelOverrides == nullptr || !mModelOverrides->HasInstances()) return;
        mShadowModel3DShader.UseProgramGL();
        const auto& u = mShadowModel3DUniforms;
        ShaderProgramHandle::SetUniform(u.mLightSpaceMatrix,
            ModelOverrides::RelativeTo(lightSpaceMatrix, origin));
        ShaderProgramHandle::SetUniform(u.mModelTexture, static_cast<int>(sModelTextureUnit));
        const auto cull = ScopedCapability{GL_CULL_FACE, false};
        mModelOverrides->DrawInstances(origin, [&](const Model3D& model)
        {
            for (const auto& primitive : model.GetPrimitives())
            {
                BindModelTexture(primitive, u);
                ShaderProgramHandle::SetUniform(u.mBaseAlpha, Float{primitive.mBaseColor.a});
                ShaderProgramHandle::SetUniform(u.mAlphaCutoff, Float{primitive.mAlphaCutoff});
                glBindVertexArray(primitive.mVao.Get());
                glDrawElementsInstanced(GL_TRIANGLES, primitive.mIndexCount, GL_UNSIGNED_INT,
                    nullptr, model.GetInstanceCount());
            }
        });
        glBindVertexArray(0);
        glActiveTexture(GL_TEXTURE0);
    }

    static void BindModelTexture(const Model3D::Primitive& primitive, const ModelShaderUniforms& u)
    {
        const bool textured = primitive.mTexture != 0;
        ShaderProgramHandle::SetUniform(u.mUseTexture, textured ? 1 : 0);
        glActiveTexture(GL_TEXTURE0 + sModelTextureUnit);
        glBindTexture(GL_TEXTURE_2D, primitive.mTexture);
    }

    // Unit of the 3D models' textures (0: zone textures, 1: shadow map,
    // 4 and 5: clouds)
    static constexpr GLuint sModelTextureUnit = 2;
    static constexpr GLuint sWaterFieldUnit = 3;
    static constexpr GLuint sWaterFoamUnit = 8;
    static constexpr GLuint sWaterNoiseUnit = 9;
    // Half the open sea's square, world units (the far plane is at 4000)
    static constexpr float sOceanExtent = 4000.0f;

public:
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
        shader.SetUniform(mShadowMapShaderUniforms.mNoShadowLayers, mWaterLayers);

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

            if (mModelOverrides && mModelOverrides->Replaces(&renderData, offset))
            {
                mModelOverrides->AddInstance(offset, modelMatrix);
                return;
            }

            shader.SetUniform(mShadowMapShaderUniforms.mM, modelMatrix);

            glDrawElementsBaseVertex(
                GL_TRIANGLES,
                length,
                GL_UNSIGNED_INT,
                (void*) (offset * sizeof(GLuint)),
                offset
            );
        });

        DrawModelShadows(lightSpaceMatrix, lightCamera.GetNormalisedPosition());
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
    ShaderProgramHandle mOceanShader;
    WorldShaderUniforms mOceanShaderUniforms;
    GLuint mOceanViewProjection;
    GLuint mOceanCentre;
    GLuint mOceanExtent;
    GLVertexArray mOceanVertices;
    // The grid's points (attribute 0) and its triangles
    GLBufferObject mOceanCorners;
    GLBufferObject mOceanIndices;
    GLTexture mWaterNoise{};
    glm::vec2 mWaterLayers{-1000.0f};
    // Lines along each side of the open sea grid
    static constexpr unsigned sOceanLines = 161;
    ShaderProgramHandle mModel3DShader;
    WorldShaderUniforms mModel3DWorld;
    ModelShaderUniforms mModel3DUniforms;
    ShaderProgramHandle mShadowModel3DShader;
    ModelShaderUniforms mShadowModel3DUniforms;
    // Sprites drawn as 3D models (not owned), may be null
    ModelOverrides* mModelOverrides{nullptr};
    ShaderProgramHandle mPickShader;
    PickShaderUniforms mPickShaderUniforms;
    ShaderProgramHandle mPickSpriteShader;
    PickShaderUniforms mPickSpriteShaderUniforms;
    ShaderProgramHandle mShadowMapShader;
    DepthMapShaderUniforms mShadowMapShaderUniforms;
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
    SkyRenderer mSky;
};

}
