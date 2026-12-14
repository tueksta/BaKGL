#include "graphics/postProcess.hpp"

#include "com/logger.hpp"

#include <algorithm>

namespace Graphics {

namespace {
ShaderProgramHandle Compile(const char* vertex, const char* fragment)
{
    auto shader = ShaderProgram{vertex, fragment};
    return shader.Compile();
}
}

PostProcess::PostProcess(int width, int height, int samples)
:
    mWidth{std::max(width, 1)},
    mHeight{std::max(height, 1)},
    mSamples{std::max(samples, 1)},
    mHalfWidth{std::max(mWidth / 2, 1)},
    mHalfHeight{std::max(mHeight / 2, 1)},
    mRaysShader{Compile("godRays.vert.glsl", "godRays.frag.glsl")},
    mAoShader{Compile("ambientOcclusion.vert.glsl", "ambientOcclusion.frag.glsl")},
    mCompositeShader{Compile("composite.vert.glsl", "composite.frag.glsl")},
    mCopyShader{Compile("copy.vert.glsl", "copy.frag.glsl")},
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
    mCopyPicture{mCopyShader.GetUniformLocation("picture")}
{
    // Multisampled scene image
    glGenRenderbuffers(1, &mSceneColor);
    glBindRenderbuffer(GL_RENDERBUFFER, mSceneColor);
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, mSamples, GL_RGBA8, mWidth, mHeight);
    glGenRenderbuffers(1, &mSceneDepth);
    glBindRenderbuffer(GL_RENDERBUFFER, mSceneDepth);
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, mSamples, GL_DEPTH_COMPONENT24, mWidth, mHeight);
    glBindRenderbuffer(GL_RENDERBUFFER, 0);

    glGenFramebuffers(1, &mSceneFbo);
    glBindFramebuffer(GL_FRAMEBUFFER, mSceneFbo);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, mSceneColor);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, mSceneDepth);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        Logging::LogError("PostProcess") << "Scene framebuffer incomplete\n";

    // Resolved colour and depth
    mColorTexture = MakeTexture(mWidth, mHeight, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, GL_LINEAR);
    mDepthTexture = MakeTexture(mWidth, mHeight, GL_DEPTH_COMPONENT24, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, GL_NEAREST);
    glGenFramebuffers(1, &mResolveFbo);
    glBindFramebuffer(GL_FRAMEBUFFER, mResolveFbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, mColorTexture, 0);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, mDepthTexture, 0);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        Logging::LogError("PostProcess") << "Resolve framebuffer incomplete\n";

    // God rays and ambient occlusion, half resolution
    mRaysTexture = MakeTexture(mHalfWidth, mHalfHeight, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, GL_LINEAR);
    glGenFramebuffers(1, &mRaysFbo);
    glBindFramebuffer(GL_FRAMEBUFFER, mRaysFbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, mRaysTexture, 0);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        Logging::LogError("PostProcess") << "God rays framebuffer incomplete\n";
    mAoTexture = MakeTexture(mHalfWidth, mHalfHeight, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, GL_LINEAR);
    glGenFramebuffers(1, &mAoFbo);
    glBindFramebuffer(GL_FRAMEBUFFER, mAoFbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, mAoTexture, 0);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        Logging::LogError("PostProcess") << "Ambient occlusion framebuffer incomplete\n";

    // Finished picture
    mFinalTexture = MakeTexture(mWidth, mHeight, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, GL_NEAREST);
    glGenFramebuffers(1, &mFinalFbo);
    glBindFramebuffer(GL_FRAMEBUFFER, mFinalFbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, mFinalTexture, 0);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        Logging::LogError("PostProcess") << "Final framebuffer incomplete\n";

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glGenVertexArrays(1, &mVao);

    Logging::LogInfo("PostProcess") << "Scene image " << mWidth << "x" << mHeight
        << " samples: " << mSamples << "\n";
}

PostProcess::~PostProcess()
{
    glDeleteVertexArrays(1, &mVao);
    glDeleteFramebuffers(1, &mFinalFbo);
    glDeleteTextures(1, &mFinalTexture);
    glDeleteFramebuffers(1, &mAoFbo);
    glDeleteFramebuffers(1, &mRaysFbo);
    glDeleteFramebuffers(1, &mResolveFbo);
    glDeleteFramebuffers(1, &mSceneFbo);
    const GLuint textures[] = {mAoTexture, mRaysTexture, mColorTexture, mDepthTexture};
    glDeleteTextures(4, textures);
    const GLuint renderbuffers[] = {mSceneColor, mSceneDepth};
    glDeleteRenderbuffers(2, renderbuffers);
}

GLuint PostProcess::MakeTexture(int width, int height, GLint internalFormat,
    GLenum format, GLenum type, GLint filter)
{
    GLuint id = 0;
    glGenTextures(1, &id);
    glBindTexture(GL_TEXTURE_2D, id);
    glTexImage2D(GL_TEXTURE_2D, 0, internalFormat, width, height, 0, format, type, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, 0);
    return id;
}

void PostProcess::BeginScene()
{
    glBindFramebuffer(GL_FRAMEBUFFER, mSceneFbo);
    glViewport(0, 0, mWidth, mHeight);
    glClearColor(0, 0, 0, 0);
    glClearDepth(1.0);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

void PostProcess::EndScene(const Effects& effects, glm::ivec4 windowViewport)
{
    // Resolve the multisampled image into plain textures
    glBindFramebuffer(GL_READ_FRAMEBUFFER, mSceneFbo);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, mResolveFbo);
    glBlitFramebuffer(0, 0, mWidth, mHeight, 0, 0, mWidth, mHeight,
        GL_COLOR_BUFFER_BIT, GL_NEAREST);
    glBlitFramebuffer(0, 0, mWidth, mHeight, 0, 0, mWidth, mHeight,
        GL_DEPTH_BUFFER_BIT, GL_NEAREST);

    const GLboolean depthTest = glIsEnabled(GL_DEPTH_TEST);
    const GLboolean blend = glIsEnabled(GL_BLEND);
    const GLboolean cull = glIsEnabled(GL_CULL_FACE);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    glDepthMask(GL_FALSE);
    glBindVertexArray(mVao);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, mColorTexture);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, mDepthTexture);

    // Half resolution passes
    glViewport(0, 0, mHalfWidth, mHalfHeight);

    const auto& godRays = effects.mGodRays;
    glBindFramebuffer(GL_FRAMEBUFFER, mRaysFbo);
    mRaysShader.UseProgramGL();
    ShaderProgramHandle::SetUniform(mRaysSceneColor, 0);
    ShaderProgramHandle::SetUniform(mRaysSceneDepth, 1);
    ShaderProgramHandle::SetUniform(mRaysSunPosition, godRays.mSunPosition);
    ShaderProgramHandle::SetUniform(mRaysAspect,
        Float{static_cast<float>(mWidth) / static_cast<float>(mHeight)});
    ShaderProgramHandle::SetUniform(mRaysStrength, Float{godRays.mStrength});
    glDrawArrays(GL_TRIANGLES, 0, 3);

    const auto& ao = effects.mAmbientOcclusion;
    glBindFramebuffer(GL_FRAMEBUFFER, mAoFbo);
    if (ao.mStrength > 0.0f)
    {
        mAoShader.UseProgramGL();
        ShaderProgramHandle::SetUniform(mAoSceneDepth, 1);
        ShaderProgramHandle::SetUniform(mAoProjection, ao.mProjection);
        ShaderProgramHandle::SetUniform(mAoInverseProjection, glm::inverse(ao.mProjection));
        ShaderProgramHandle::SetUniform(mAoRadius, Float{ao.mRadius});
        ShaderProgramHandle::SetUniform(mAoMaxDistance, Float{ao.mMaxDistance});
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
    if (depthTest) glEnable(GL_DEPTH_TEST);
    if (blend) glEnable(GL_BLEND);
    if (cull) glEnable(GL_CULL_FACE);
}

void PostProcess::Composite(glm::ivec4 windowViewport)
{
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, mColorTexture);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, mDepthTexture);
    // Composite and grade into the finished picture
    glBindFramebuffer(GL_FRAMEBUFFER, mFinalFbo);
    glViewport(0, 0, mWidth, mHeight);
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, mRaysTexture);
    glActiveTexture(GL_TEXTURE3);
    glBindTexture(GL_TEXTURE_2D, mAoTexture);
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
    glDrawArrays(GL_TRIANGLES, 0, 3);

    CopyToWindow(windowViewport);
}

// The GL state needed: no depth test, blending or culling, the VAO bound
void PostProcess::CopyToWindow(glm::ivec4 windowViewport)
{
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(windowViewport.x, windowViewport.y, windowViewport.z, windowViewport.w);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, mFinalTexture);
    mCopyShader.UseProgramGL();
    ShaderProgramHandle::SetUniform(mCopyPicture, 0);
    glDrawArrays(GL_TRIANGLES, 0, 3);
}

void PostProcess::RedrawLast(glm::ivec4 windowViewport)
{
    // Just a copy of the finished picture
    if (!mHasFrame) return;
    const GLboolean depthTest = glIsEnabled(GL_DEPTH_TEST);
    const GLboolean blend = glIsEnabled(GL_BLEND);
    const GLboolean cull = glIsEnabled(GL_CULL_FACE);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    glDepthMask(GL_FALSE);
    glBindVertexArray(mVao);
    CopyToWindow(windowViewport);
    glBindVertexArray(0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glDepthMask(GL_TRUE);
    if (depthTest) glEnable(GL_DEPTH_TEST);
    if (blend) glEnable(GL_BLEND);
    if (cull) glEnable(GL_CULL_FACE);
}

}
