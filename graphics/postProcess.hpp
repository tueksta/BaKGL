#pragma once

#include "graphics/shaderProgram.hpp"

#include <GL/glew.h>
#include <glm/glm.hpp>

namespace Graphics {

// Post processing for the 3D view. The scene is drawn into an off-screen,
// multisampled image (same anti-aliasing as the window), resolved into
// colour and depth textures, and then drawn into the window by passes that
// can read the whole image: for now god rays.
//
//   BeginScene()  bind the off-screen image (viewport = whole image)
//   ... draw sky and world as before ...
//   EndScene()    resolve, god rays at half resolution, composite into the
//                 window at the 3D view's viewport
class PostProcess
{
public:
    struct GodRays
    {
        glm::vec2 mSunPosition{0.5f};   // on the screen, 0 to 1
        float mStrength{0.0f};          // 0 = off
    };

    PostProcess(int width, int height, int samples);
    ~PostProcess();

    PostProcess(const PostProcess&) = delete;
    PostProcess& operator=(const PostProcess&) = delete;

    void BeginScene();
    void EndScene(const GodRays& godRays, glm::ivec4 windowViewport);

    glm::ivec2 GetSize() const { return {mWidth, mHeight}; }

private:
    static GLuint MakeTexture(int width, int height, GLint internalFormat,
        GLenum format, GLenum type, GLint filter);

    int mWidth;
    int mHeight;
    int mSamples;

    // Multisampled image the scene is drawn into
    GLuint mSceneFbo{0};
    GLuint mSceneColor{0};
    GLuint mSceneDepth{0};
    // Resolved (single sample) colour and depth, read by the passes
    GLuint mResolveFbo{0};
    GLuint mColorTexture{0};
    GLuint mDepthTexture{0};
    // God rays at half resolution
    GLuint mRaysFbo{0};
    GLuint mRaysTexture{0};
    int mRaysWidth;
    int mRaysHeight;

    GLuint mVao{0};
    ShaderProgramHandle mRaysShader;
    ShaderProgramHandle mCompositeShader;
    GLuint mRaysSceneColor, mRaysSceneDepth, mRaysSunPosition, mRaysAspect, mRaysStrength;
    GLuint mCompositeSceneColor, mCompositeGodRays;
};

}
