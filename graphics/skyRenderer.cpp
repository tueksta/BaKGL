#include "graphics/skyRenderer.hpp"

#include <glm/gtc/type_ptr.hpp>

#include <algorithm>
#include <cmath>

namespace Graphics {

namespace {

ShaderProgramHandle Compile(const char* vertex, const char* fragment)
{
    auto shader = ShaderProgram{vertex, fragment};
    return shader.Compile();
}

// Where a ray from inside the dome meets it (same as CloudDomeHit in
// shaders/cloudDome.glsl); false if it does not
bool CloudDomeHit(const CloudLayer& clouds, glm::vec3 origin, glm::vec3 dir, glm::vec3& hit)
{
    if (clouds.mDomeRadii.x <= 0.0f) return false;
    const auto scale = glm::vec3{clouds.mDomeRadii.x, clouds.mDomeRadii.y, clouds.mDomeRadii.x};
    const auto o = (origin - clouds.mDomeCentre) / scale;
    const auto d = dir / scale;
    const auto a = glm::dot(d, d);
    const auto b = glm::dot(o, d);
    const auto c = glm::dot(o, o) - 1.0f;
    const auto disc = b * b - a * c;
    if (disc < 0.0f) return false;
    const auto t = (-b + std::sqrt(disc)) / a;
    if (t <= 0.0f) return false;
    hit = origin + dir * t;
    return true;
}

}

SkyRenderer::SkyRenderer()
:
    mSkyShader{Compile("sky.vert.glsl", "sky.frag.glsl")},
    mCloudShadowShader{Compile("fullscreen.vert.glsl", "cloudShadow.frag.glsl")},
    mVao{GLVertexArray::Create()},
    mSkyUniforms{},
    mCloudShadowUniforms{},
    mCloudCube{GLTexture::Create()},
    mCloudCubeFbo{GLFramebuffer::Create()},
    mCloudShadowTexture{MakeTexture2D(sCloudShadowTexels, sCloudShadowTexels,
        GL_R8, GL_RED, GL_UNSIGNED_BYTE, GL_LINEAR)},
    mCloudShadowFbo{MakeColorFramebuffer("Cloud shadow", mCloudShadowTexture.Get())}
{
    const auto S = [&](const char* name){ return mSkyShader.GetUniformLocation(name); };
    mSkyUniforms = SkyUniforms{
        .mInvViewProjection = S("invViewProjection"),
        .mCameraPosition = S("cameraPosition"),
        .mSunDirection = S("sunDirection"),
        .mBrightness = S("brightness"),
        .mBetaRayleigh = S("betaRayleigh"),
        .mBetaOzone = S("betaOzone"),
        .mBetaMie = S("betaMie"),
        .mSunAirOffset = S("sunAirOffset"),
        .mSkyTint = S("skyTint"),
        .mDuskColor = S("duskColor"),
        .mDuskStrength = S("duskStrength"),
        .mExoticNight = S("exoticNight"),
        .mSunRadius = S("sunRadius"),
        .mSunColor = S("sunColor"),
        .mCoronaColor = S("coronaColor"),
        .mCompanionDirection = S("companionDirection"),
        .mCompanionRadius = S("companionRadius"),
        .mCompanionColor = S("companionColor"),
        .mBodyCount = S("bodyCount"),
        .mBodyDirection = S("bodyDirection"),
        .mBodyRadius = S("bodyRadius"),
        .mBodyColor = S("bodyColor"),
        .mBodyPhase = S("bodyPhase"),
        .mBodyStyle = S("bodyStyle"),
        .mSkyAngle = S("skyAngle"),
        .mMoonLight = S("moonLight"),
        .mCloudCover = S("cloudCover"),
        .mCloudOffset = S("cloudOffset"),
        .mCloudScale = S("cloudScale"),
        .mDomeCentre = S("domeCentre"),
        .mDomeRadii = S("domeRadii"),
        .mSkyMode = S("skyMode"),
        .mCacheFace = S("cacheFace"),
        .mCacheSize = S("cacheSize"),
        .mCloudCache = S("cloudCache"),
        .mPhysicalSky = S("physicalSky"),
        .mAtmosphereTransmittance = S("atmosphereTransmittance"),
        .mAtmosphereSkyView = S("atmosphereSkyView"),
        .mAtmosphereCameraHeight = S("atmosphereCameraHeight"),
        .mAtmosphereExposure = S("atmosphereExposure")};
    mSkyAirUniforms = AirUniforms::For(mSkyShader);

    const auto C = [&](const char* name){ return mCloudShadowShader.GetUniformLocation(name); };
    mCloudShadowUniforms = CloudShadowUniforms{
        .mRegionOrigin = C("regionOrigin"),
        .mRegionSize = C("regionSize"),
        .mCloudCover = C("cloudCover"),
        .mCloudOffset = C("cloudOffset"),
        .mCloudScale = C("cloudScale"),
        .mDomeCentre = C("domeCentre"),
        .mDomeRadii = C("domeRadii")};

    glBindTexture(GL_TEXTURE_CUBE_MAP, mCloudCube.Get());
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
}

void SkyRenderer::Draw(const glm::mat4& viewProjection, glm::vec3 cameraPosition, const SkyState& sky)
{
    using P = ShaderProgramHandle;
    const auto& u = mSkyUniforms;
    // The atmosphere tables first (they use programs and framebuffers of
    // their own)
    if (sky.mPhysical)
        mAtmosphere.Update(sky.mAtmosphere, sky.mSunDirection);

    mSkyShader.UseProgramGL();
    P::SetUniform(u.mPhysicalSky, sky.mPhysical ? 1 : 0);
    if (sky.mPhysical)
    {
        mSkyAirUniforms.Set(sky.mAtmosphere);
        P::SetUniform(u.mAtmosphereTransmittance, static_cast<int>(Atmosphere::sTransmittanceUnit));
        P::SetUniform(u.mAtmosphereSkyView, static_cast<int>(Atmosphere::sSkyViewUnit));
        P::SetUniform(u.mAtmosphereCameraHeight, Float{Atmosphere::sCameraHeight});
        P::SetUniform(u.mAtmosphereExposure, Float{sAtmosphereExposure});
        glActiveTexture(GL_TEXTURE0 + Atmosphere::sTransmittanceUnit);
        glBindTexture(GL_TEXTURE_2D, mAtmosphere.GetTransmittance());
        glActiveTexture(GL_TEXTURE0 + Atmosphere::sSkyViewUnit);
        glBindTexture(GL_TEXTURE_2D, mAtmosphere.GetSkyView());
        glActiveTexture(GL_TEXTURE0);
    }
    P::SetUniform(u.mInvViewProjection, glm::inverse(viewProjection));
    P::SetUniform(u.mCameraPosition, cameraPosition);
    P::SetUniform(u.mSunDirection, sky.mSunDirection);
    P::SetUniform(u.mBrightness, Float{sky.mBrightness});
    P::SetUniform(u.mBetaRayleigh, sky.mBetaRayleigh);
    P::SetUniform(u.mBetaOzone, sky.mBetaOzone);
    P::SetUniform(u.mBetaMie, sky.mBetaMie);
    P::SetUniform(u.mSunAirOffset, Float{sky.mSunAirOffset});
    P::SetUniform(u.mDuskColor, sky.mDuskColor);
    P::SetUniform(u.mDuskStrength, Float{sky.mDuskStrength});
    P::SetUniform(u.mExoticNight, Float{sky.mExoticNight});
    P::SetUniform(u.mSkyTint, sky.mTint);
    P::SetUniform(u.mSunRadius, Float{sky.mSunRadius});
    P::SetUniform(u.mSunColor, sky.mSunColor);
    P::SetUniform(u.mCoronaColor, sky.mCoronaColor);
    P::SetUniform(u.mCompanionDirection, sky.mCompanionDirection);
    P::SetUniform(u.mCompanionRadius, Float{sky.mCompanionRadius});
    P::SetUniform(u.mCompanionColor, sky.mCompanionColor);
    P::SetUniform(u.mCloudCover, Float{sky.mClouds.mCover});
    P::SetUniform(u.mCloudOffset, sky.mClouds.mOffset);
    P::SetUniform(u.mCloudScale, Float{sky.mClouds.mScale});
    P::SetUniform(u.mDomeCentre, sky.mClouds.mDomeCentre);
    P::SetUniform(u.mDomeRadii, sky.mClouds.mDomeRadii);
    P::SetUniform(u.mMoonLight, Float{sky.mMoonLight});
    P::SetUniform(u.mSkyAngle, Float{sky.mSkyAngle});

    // The moons and planets as whole arrays, one call each
    const auto count = std::min(sky.mBodies.size(), sMaxBodies);
    std::array<glm::vec3, sMaxBodies> directions{};
    std::array<glm::vec3, sMaxBodies> colors{};
    std::array<float, sMaxBodies> radii{};
    std::array<float, sMaxBodies> phases{};
    std::array<float, sMaxBodies> styles{};
    for (std::size_t i = 0; i < count; ++i)
    {
        const auto& body = sky.mBodies[i];
        directions[i] = body.mDirection;
        colors[i] = body.mColor;
        radii[i] = body.mRadius;
        phases[i] = body.mPhase;
        styles[i] = body.mStyle;
    }
    const auto n = static_cast<GLsizei>(count);
    P::SetUniform(u.mBodyCount, static_cast<int>(count));
    if (n > 0)
    {
        glUniform3fv(u.mBodyDirection, n, glm::value_ptr(directions[0]));
        glUniform3fv(u.mBodyColor, n, glm::value_ptr(colors[0]));
        glUniform1fv(u.mBodyRadius, n, radii.data());
        glUniform1fv(u.mBodyPhase, n, phases.data());
        glUniform1fv(u.mBodyStyle, n, styles.data());
    }

    const auto depthTest = ScopedCapability{GL_DEPTH_TEST, false};
    const auto cull = ScopedCapability{GL_CULL_FACE, false};
    // Written as it is: its alpha tells the post effects how open the sky is
    const auto blend = ScopedCapability{GL_BLEND, false};
    glDepthMask(GL_FALSE);
    glBindVertexArray(mVao.Get());

    UpdateCloudCache(cameraPosition, sky);

    P::SetUniform(u.mSkyMode, 0);
    P::SetUniform(u.mCloudCache, static_cast<int>(sCloudCacheUnit));
    glActiveTexture(GL_TEXTURE0 + sCloudCacheUnit);
    glBindTexture(GL_TEXTURE_CUBE_MAP, mCloudCube.Get());
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindTexture(GL_TEXTURE_CUBE_MAP, 0);
    glActiveTexture(GL_TEXTURE0);

    glBindVertexArray(0);
    glDepthMask(GL_TRUE);
}

// The sky shader and its vertex array are bound
void SkyRenderer::UpdateCloudCache(glm::vec3 cameraPosition, const SkyState& sky)
{
    const auto sun = glm::normalize(sky.mSunDirection);
    const auto& clouds = sky.mClouds;
    const bool jumped = !mCloudCacheValid
        || clouds.mDomeCentre != mCachedClouds.mDomeCentre
        || clouds.mDomeRadii != mCachedClouds.mDomeRadii
        || std::abs(clouds.mCover - mCachedClouds.mCover) > 0.05f
        || glm::dot(sun, mCachedSun) < 0.9995f
        || glm::length(cameraPosition - mCachedCameraPosition) > 1000.0f;

    // Faces to redraw this frame (the one below the horizon, 3, only on a
    // full redraw); smaller drifts are followed face by face
    static constexpr std::array<int, 5> sAboveFaces{0, 1, 2, 4, 5};
    std::array<int, 6> faces{};
    std::size_t faceCount = 0;
    if (jumped)
    {
        for (int face = 0; face < 6; ++face) faces[faceCount++] = face;
        mCloudCacheValid = true;
    }
    else
    {
        faces[faceCount++] = sAboveFaces[mNextCloudFace];
        mNextCloudFace = (mNextCloudFace + 1) % sAboveFaces.size();
    }
    mCachedClouds = clouds;
    mCachedSun = sun;
    mCachedCameraPosition = cameraPosition;

    const auto restore = ScopedFramebuffer{};
    glBindFramebuffer(GL_FRAMEBUFFER, mCloudCubeFbo.Get());
    glViewport(0, 0, sCloudCacheSize, sCloudCacheSize);
    ShaderProgramHandle::SetUniform(mSkyUniforms.mSkyMode, 1);
    ShaderProgramHandle::SetUniform(mSkyUniforms.mCacheSize, Float{static_cast<float>(sCloudCacheSize)});
    for (std::size_t i = 0; i < faceCount; ++i)
    {
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
            GL_TEXTURE_CUBE_MAP_POSITIVE_X + faces[i], mCloudCube.Get(), 0);
        ShaderProgramHandle::SetUniform(mSkyUniforms.mCacheFace, faces[i]);
        glDrawArrays(GL_TRIANGLES, 0, 3);
    }
}

void SkyRenderer::UpdateCloudShadows(
    glm::vec3 lightDirection,
    const CloudLayer& clouds,
    float strength,
    glm::vec3 cameraPosition)
{
    mCloudShadowStrength = 0.0f;
    const auto toSun = -glm::normalize(lightDirection);
    if (strength <= 0.0f || !clouds.IsVisible() || toSun.y < 0.05f)
        return;

    // Where the sunlight reaching the camera passes the dome
    auto hit = glm::vec3{};
    if (!CloudDomeHit(clouds, cameraPosition, toSun, hit))
        return;

    // Snapped to whole texels, so the shadows do not shimmer as the square
    // follows the camera
    const auto texel = sCloudShadowRegion / static_cast<float>(sCloudShadowTexels);
    mCloudShadowOrigin = glm::floor(
        (glm::vec2{hit.x, hit.z} - sCloudShadowRegion * 0.5f) / texel) * texel;

    const auto restore = ScopedFramebuffer{};
    const auto depthTest = ScopedCapability{GL_DEPTH_TEST, false};
    const auto blend = ScopedCapability{GL_BLEND, false};

    glBindFramebuffer(GL_FRAMEBUFFER, mCloudShadowFbo.Get());
    glViewport(0, 0, sCloudShadowTexels, sCloudShadowTexels);
    mCloudShadowShader.UseProgramGL();
    const auto& u = mCloudShadowUniforms;
    ShaderProgramHandle::SetUniform(u.mRegionOrigin, mCloudShadowOrigin);
    ShaderProgramHandle::SetUniform(u.mRegionSize, Float{sCloudShadowRegion});
    ShaderProgramHandle::SetUniform(u.mCloudCover, Float{clouds.mCover});
    ShaderProgramHandle::SetUniform(u.mCloudOffset, clouds.mOffset);
    ShaderProgramHandle::SetUniform(u.mCloudScale, Float{clouds.mScale});
    ShaderProgramHandle::SetUniform(u.mDomeCentre, clouds.mDomeCentre);
    ShaderProgramHandle::SetUniform(u.mDomeRadii, clouds.mDomeRadii);
    glBindVertexArray(mVao.Get());
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);

    mCloudShadowStrength = strength;
}

SkyRenderer::CloudShadows SkyRenderer::GetCloudShadows() const
{
    return CloudShadows{
        mCloudShadowTexture.Get(),
        mCloudShadowOrigin,
        sCloudShadowRegion,
        mCloudShadowStrength};
}

}
