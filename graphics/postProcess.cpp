#include "graphics/postProcess.hpp"

#include "com/logger.hpp"

#include <algorithm>
#include <cmath>

namespace Graphics {

namespace {
// A full screen pass: fullscreen.vert.glsl and the given fragment shader
ShaderProgramHandle CompilePass(const char* fragment)
{
    auto shader = ShaderProgram{"fullscreen.vert.glsl", fragment};
    return shader.Compile();
}
}

PostProcess::PostProcess(int width, int height, int samples, float margin)
:
    mVisibleWidth{std::max(width, 1)},
    mVisibleHeight{std::max(height, 1)},
    mMarginX{static_cast<int>(std::round(mVisibleWidth * std::max(margin, 0.0f)))},
    mMarginY{static_cast<int>(std::round(mVisibleHeight * std::max(margin, 0.0f)))},
    mWidth{mVisibleWidth + 2 * mMarginX},
    mHeight{mVisibleHeight + 2 * mMarginY},
    mSamples{std::max(samples, 1)},
    mHalfWidth{std::max(mWidth / 2, 1)},
    mHalfHeight{std::max(mHeight / 2, 1)},
    mRaysShader{CompilePass("godRays.frag.glsl")},
    mAoShader{CompilePass("ambientOcclusion.frag.glsl")},
    mCompositeShader{CompilePass("composite.frag.glsl")},
    mCopyShader{CompilePass("copy.frag.glsl")},
    mRaysSceneColor{mRaysShader.GetUniformLocation("sceneColor")},
    mRaysSceneDepth{mRaysShader.GetUniformLocation("sceneDepth")},
    mRaysSunPosition{mRaysShader.GetUniformLocation("sunPosition")},
    mRaysAspect{mRaysShader.GetUniformLocation("aspect")},
    mRaysStrength{mRaysShader.GetUniformLocation("strength")},
    mAoSceneDepth{mAoShader.GetUniformLocation("sceneDepth")},
    mAoProjection{mAoShader.GetUniformLocation("projection")},
    mAoInverseProjection{mAoShader.GetUniformLocation("inverseProjection")},
    mAoRadius{mAoShader.GetUniformLocation("radius")},
    mAoMaxDistance{mAoShader.GetUniformLocation("maxDistance")},
    mAoSceneNormal{mAoShader.GetUniformLocation("sceneNormal")},
    mCompositeSceneColor{mCompositeShader.GetUniformLocation("sceneColor")},
    mCompositeGodRays{mCompositeShader.GetUniformLocation("godRays")},
    mCompositeAo{mCompositeShader.GetUniformLocation("ambientOcclusion")},
    mCompositeDepth{mCompositeShader.GetUniformLocation("sceneDepth")},
    mCompositeAoTexel{mCompositeShader.GetUniformLocation("aoTexel")},
    mCompositeAoStrength{mCompositeShader.GetUniformLocation("aoStrength")},
    mCompositeSaturation{mCompositeShader.GetUniformLocation("saturation")},
    mCompositeContrast{mCompositeShader.GetUniformLocation("contrast")},
    mCompositeShadowTint{mCompositeShader.GetUniformLocation("shadowTint")},
    mCompositeHighlightTint{mCompositeShader.GetUniformLocation("highlightTint")},
    mCompositeExposure{mCompositeShader.GetUniformLocation("exposure")},
    mCompositeViewRect{mCompositeShader.GetUniformLocation("viewRect")},
    mCopyPicture{mCopyShader.GetUniformLocation("picture")}
{
    // Multisampled scene image
    mSceneColor = GLRenderbuffer::Create();
    glBindRenderbuffer(GL_RENDERBUFFER, mSceneColor.Get());
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, mSamples, GL_RGBA8, mWidth, mHeight);
    mSceneDepth = GLRenderbuffer::Create();
    glBindRenderbuffer(GL_RENDERBUFFER, mSceneDepth.Get());
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, mSamples, GL_DEPTH_COMPONENT24, mWidth, mHeight);
    glBindRenderbuffer(GL_RENDERBUFFER, 0);

    mSceneFbo = GLFramebuffer::Create();
    glBindFramebuffer(GL_FRAMEBUFFER, mSceneFbo.Get());
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, mSceneColor.Get());
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, mSceneDepth.Get());
    // and the smooth surface directions, for the ambient occlusion (see
    // sceneNormal.glsl)
    mSceneNormal = GLRenderbuffer::Create();
    glBindRenderbuffer(GL_RENDERBUFFER, mSceneNormal.Get());
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, mSamples, GL_RGBA8, mWidth, mHeight);
    glBindRenderbuffer(GL_RENDERBUFFER, 0);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_RENDERBUFFER, mSceneNormal.Get());
    const GLenum sceneBuffers[] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1};
    glDrawBuffers(2, sceneBuffers);
    CheckFramebuffer("Scene");
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    // Resolved colour and depth
    mColorTexture = MakeTexture2D(mWidth, mHeight, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, GL_LINEAR);
    mDepthTexture = MakeTexture2D(mWidth, mHeight, GL_DEPTH_COMPONENT24, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, GL_NEAREST);
    mResolveFbo = MakeColorFramebuffer("Resolve", mColorTexture.Get(), mDepthTexture.Get());
    mNormalTexture = MakeTexture2D(mWidth, mHeight, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, GL_NEAREST);
    mNormalResolveFbo = MakeColorFramebuffer("Normal resolve", mNormalTexture.Get());

    // God rays and ambient occlusion, half resolution
    mRaysTexture = MakeTexture2D(mHalfWidth, mHalfHeight, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, GL_LINEAR);
    mRaysFbo = MakeColorFramebuffer("God rays", mRaysTexture.Get());
    mAoTexture = MakeTexture2D(mHalfWidth, mHalfHeight, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, GL_LINEAR);
    mAoFbo = MakeColorFramebuffer("Ambient occlusion", mAoTexture.Get());

    // Finished picture: the visible part only
    mFinalTexture = MakeTexture2D(mVisibleWidth, mVisibleHeight, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, GL_NEAREST);
    mFinalFbo = MakeColorFramebuffer("Final", mFinalTexture.Get());

    mVao = GLVertexArray::Create();

    Logging::LogInfo("PostProcess") << "Scene image " << mWidth << "x" << mHeight
        << " (visible " << mVisibleWidth << "x" << mVisibleHeight
        << ") samples: " << mSamples << "\n";
}

glm::vec2 PostProcess::GetViewScale() const
{
    return {
        static_cast<float>(mVisibleWidth) / static_cast<float>(mWidth),
        static_cast<float>(mVisibleHeight) / static_cast<float>(mHeight)};
}

void PostProcess::BeginScene()
{
    glBindFramebuffer(GL_FRAMEBUFFER, mSceneFbo.Get());
    glViewport(0, 0, mWidth, mHeight);
    glClearColor(0, 0, 0, 0);
    glClearDepth(1.0);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

void PostProcess::EndScene(const Effects& effects, glm::ivec4 windowViewport)
{
    // Resolve the multisampled image into plain textures
    glBindFramebuffer(GL_READ_FRAMEBUFFER, mSceneFbo.Get());
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, mResolveFbo.Get());
    glBlitFramebuffer(0, 0, mWidth, mHeight, 0, 0, mWidth, mHeight,
        GL_COLOR_BUFFER_BIT, GL_NEAREST);
    glBlitFramebuffer(0, 0, mWidth, mHeight, 0, 0, mWidth, mHeight,
        GL_DEPTH_BUFFER_BIT, GL_NEAREST);
    glReadBuffer(GL_COLOR_ATTACHMENT1);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, mNormalResolveFbo.Get());
    glBlitFramebuffer(0, 0, mWidth, mHeight, 0, 0, mWidth, mHeight,
        GL_COLOR_BUFFER_BIT, GL_NEAREST);
    glReadBuffer(GL_COLOR_ATTACHMENT0);

    const auto depthTest = ScopedCapability{GL_DEPTH_TEST, false};
    const auto blend = ScopedCapability{GL_BLEND, false};
    const auto cull = ScopedCapability{GL_CULL_FACE, false};
    glDepthMask(GL_FALSE);
    glBindVertexArray(mVao.Get());

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, mColorTexture.Get());
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, mDepthTexture.Get());

    // Half resolution passes
    glViewport(0, 0, mHalfWidth, mHalfHeight);

    const auto& godRays = effects.mGodRays;
    glBindFramebuffer(GL_FRAMEBUFFER, mRaysFbo.Get());
    mRaysShader.UseProgramGL();
    ShaderProgramHandle::SetUniform(mRaysSceneColor, 0);
    ShaderProgramHandle::SetUniform(mRaysSceneDepth, 1);
    ShaderProgramHandle::SetUniform(mRaysSunPosition, godRays.mSunPosition);
    ShaderProgramHandle::SetUniform(mRaysAspect,
        Float{static_cast<float>(mWidth) / static_cast<float>(mHeight)});
    ShaderProgramHandle::SetUniform(mRaysStrength, Float{godRays.mStrength});
    glDrawArrays(GL_TRIANGLES, 0, 3);

    const auto& ao = effects.mAmbientOcclusion;
    glBindFramebuffer(GL_FRAMEBUFFER, mAoFbo.Get());
    if (ao.mStrength > 0.0f)
    {
        mAoShader.UseProgramGL();
        ShaderProgramHandle::SetUniform(mAoSceneDepth, 1);
        ShaderProgramHandle::SetUniform(mAoProjection, ao.mProjection);
        ShaderProgramHandle::SetUniform(mAoInverseProjection, glm::inverse(ao.mProjection));
        ShaderProgramHandle::SetUniform(mAoRadius, Float{ao.mRadius});
        ShaderProgramHandle::SetUniform(mAoMaxDistance, Float{ao.mMaxDistance});
        glActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D, mNormalTexture.Get());
        ShaderProgramHandle::SetUniform(mAoSceneNormal, 2);
        glDrawArrays(GL_TRIANGLES, 0, 3);
    }
    else
    {
        glClearColor(1, 1, 1, 1);
        glClear(GL_COLOR_BUFFER_BIT);
        glClearColor(0, 0, 0, 0);
    }

    mLastEffects = effects;
    mHasFrame = true;
    Composite(windowViewport);

    glBindVertexArray(0);
    const GLenum units[] = {GL_TEXTURE3, GL_TEXTURE2, GL_TEXTURE1, GL_TEXTURE0};
    for (GLenum unit : units)
    {
        glActiveTexture(unit);
        glBindTexture(GL_TEXTURE_2D, 0);
    }
    glDepthMask(GL_TRUE);
}

void PostProcess::Composite(glm::ivec4 windowViewport)
{
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, mColorTexture.Get());
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, mDepthTexture.Get());
    // Composite and grade into the finished picture
    glBindFramebuffer(GL_FRAMEBUFFER, mFinalFbo.Get());
    glViewport(0, 0, mVisibleWidth, mVisibleHeight);
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, mRaysTexture.Get());
    glActiveTexture(GL_TEXTURE3);
    glBindTexture(GL_TEXTURE_2D, mAoTexture.Get());
    const auto& grade = mLastEffects.mGrade;
    const auto& ao = mLastEffects.mAmbientOcclusion;
    mCompositeShader.UseProgramGL();
    ShaderProgramHandle::SetUniform(mCompositeSceneColor, 0);
    ShaderProgramHandle::SetUniform(mCompositeDepth, 1);
    ShaderProgramHandle::SetUniform(mCompositeGodRays, 2);
    ShaderProgramHandle::SetUniform(mCompositeAo, 3);
    ShaderProgramHandle::SetUniform(mCompositeAoTexel,
        glm::vec2{1.0f / static_cast<float>(mHalfWidth), 1.0f / static_cast<float>(mHalfHeight)});
    ShaderProgramHandle::SetUniform(mCompositeAoStrength, Float{ao.mStrength});
    ShaderProgramHandle::SetUniform(mCompositeSaturation, Float{grade.mSaturation});
    ShaderProgramHandle::SetUniform(mCompositeContrast, Float{grade.mContrast});
    ShaderProgramHandle::SetUniform(mCompositeShadowTint, grade.mShadowTint);
    ShaderProgramHandle::SetUniform(mCompositeHighlightTint, grade.mHighlightTint);
    ShaderProgramHandle::SetUniform(mCompositeExposure, Float{grade.mExposure});
    // The visible middle of the scene image: offset and size, 0 to 1
    ShaderProgramHandle::SetUniform(mCompositeViewRect, glm::vec4{
        static_cast<float>(mMarginX) / static_cast<float>(mWidth),
        static_cast<float>(mMarginY) / static_cast<float>(mHeight),
        GetViewScale()});
    glDrawArrays(GL_TRIANGLES, 0, 3);

    CopyToWindow(windowViewport);
}

// The GL state needed: no depth test, blending or culling, the VAO bound
void PostProcess::CopyToWindow(glm::ivec4 windowViewport)
{
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(windowViewport.x, windowViewport.y, windowViewport.z, windowViewport.w);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, mFinalTexture.Get());
    mCopyShader.UseProgramGL();
    ShaderProgramHandle::SetUniform(mCopyPicture, 0);
    glDrawArrays(GL_TRIANGLES, 0, 3);
}

void PostProcess::RedrawLast(glm::ivec4 windowViewport)
{
    // Just a copy of the finished picture
    if (!mHasFrame) return;
    const auto depthTest = ScopedCapability{GL_DEPTH_TEST, false};
    const auto blend = ScopedCapability{GL_BLEND, false};
    const auto cull = ScopedCapability{GL_CULL_FACE, false};
    glDepthMask(GL_FALSE);
    glBindVertexArray(mVao.Get());
    CopyToWindow(windowViewport);
    glBindVertexArray(0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glDepthMask(GL_TRUE);
}

}
