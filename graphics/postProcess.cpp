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
    mRaysWidth{std::max(mWidth / 2, 1)},
    mRaysHeight{std::max(mHeight / 2, 1)},
    mRaysShader{Compile("godRays.vert.glsl", "godRays.frag.glsl")},
    mCompositeShader{Compile("composite.vert.glsl", "composite.frag.glsl")},
    mRaysSceneColor{mRaysShader.GetUniformLocation("sceneColor")},
    mRaysSceneDepth{mRaysShader.GetUniformLocation("sceneDepth")},
    mRaysSunPosition{mRaysShader.GetUniformLocation("sunPosition")},
    mRaysAspect{mRaysShader.GetUniformLocation("aspect")},
    mRaysStrength{mRaysShader.GetUniformLocation("strength")},
    mCompositeSceneColor{mCompositeShader.GetUniformLocation("sceneColor")},
    mCompositeGodRays{mCompositeShader.GetUniformLocation("godRays")}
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

    // God rays, half resolution
    mRaysTexture = MakeTexture(mRaysWidth, mRaysHeight, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, GL_LINEAR);
    glGenFramebuffers(1, &mRaysFbo);
    glBindFramebuffer(GL_FRAMEBUFFER, mRaysFbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, mRaysTexture, 0);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        Logging::LogError("PostProcess") << "God rays framebuffer incomplete\n";

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glGenVertexArrays(1, &mVao);

    Logging::LogInfo("PostProcess") << "Scene image " << mWidth << "x" << mHeight
        << " samples: " << mSamples << "\n";
}

PostProcess::~PostProcess()
{
    glDeleteVertexArrays(1, &mVao);
    glDeleteFramebuffers(1, &mRaysFbo);
    glDeleteFramebuffers(1, &mResolveFbo);
    glDeleteFramebuffers(1, &mSceneFbo);
    const GLuint textures[] = {mRaysTexture, mColorTexture, mDepthTexture};
    glDeleteTextures(3, textures);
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

void PostProcess::EndScene(const GodRays& godRays, glm::ivec4 windowViewport)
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

    // God rays at half resolution
    glBindFramebuffer(GL_FRAMEBUFFER, mRaysFbo);
    glViewport(0, 0, mRaysWidth, mRaysHeight);
    mRaysShader.UseProgramGL();
    ShaderProgramHandle::SetUniform(mRaysSceneColor, 0);
    ShaderProgramHandle::SetUniform(mRaysSceneDepth, 1);
    ShaderProgramHandle::SetUniform(mRaysSunPosition, godRays.mSunPosition);
    ShaderProgramHandle::SetUniform(mRaysAspect,
        Float{static_cast<float>(mWidth) / static_cast<float>(mHeight)});
    ShaderProgramHandle::SetUniform(mRaysStrength, Float{godRays.mStrength});
    glDrawArrays(GL_TRIANGLES, 0, 3);

    // Composite into the window
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(windowViewport.x, windowViewport.y, windowViewport.z, windowViewport.w);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, mRaysTexture);
    mCompositeShader.UseProgramGL();
    ShaderProgramHandle::SetUniform(mCompositeSceneColor, 0);
    ShaderProgramHandle::SetUniform(mCompositeGodRays, 1);
    glDrawArrays(GL_TRIANGLES, 0, 3);

    glBindVertexArray(0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glDepthMask(GL_TRUE);
    if (depthTest) glEnable(GL_DEPTH_TEST);
    if (blend) glEnable(GL_BLEND);
    if (cull) glEnable(GL_CULL_FACE);
}

}
