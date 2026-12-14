#pragma once

#include "graphics/shaderProgram.hpp"

#include <GL/glew.h>
#include <glm/glm.hpp>

namespace Graphics {

// Post processing for the 3D view. The scene is drawn into an off-screen,
// multisampled image (same anti-aliasing as the window), resolved into
// colour and depth textures, and then drawn into the window by passes that
// can read the whole image: ambient occlusion, god rays and colour grading.
//
//   BeginScene()  bind the off-screen image (viewport = whole image)
//   ... draw sky and world as before ...
//   EndScene()    resolve; ambient occlusion and god rays at half
//                 resolution; composite and grade into the window at the 3D
//                 view's viewport
class PostProcess
{
public:
    struct GodRays
    {
        glm::vec2 mSunPosition{0.5f};   // on the screen, 0 to 1
        float mStrength{0.0f};          // 0 = off
    };

    struct AmbientOcclusion
    {
        glm::mat4 mProjection{1.0f};    // of the camera the scene was drawn with
        float mStrength{0.0f};          // 0 = off, 1 = full
        float mRadius{3.0f};            // world units
        float mMaxDistance{250.0f};     // fades out towards this distance
    };

    // Colour grading: see composite.frag.glsl
    struct Grade
    {
        float mSaturation{1.0f};
        float mContrast{0.0f};
        glm::vec3 mShadowTint{1.0f};
        glm::vec3 mHighlightTint{1.0f};
        float mExposure{1.0f};
    };

    struct Effects
    {
        GodRays mGodRays{};
        AmbientOcclusion mAmbientOcclusion{};
        Grade mGrade{};
    };

    PostProcess(int width, int height, int samples);
    ~PostProcess();

    PostProcess(const PostProcess&) = delete;
    PostProcess& operator=(const PostProcess&) = delete;

    void BeginScene();
    void EndScene(const Effects& effects, glm::ivec4 windowViewport);

    // True once a scene has been drawn
    bool HasFrame() const { return mHasFrame; }
    // Copy the last finished picture into the window again (while the game
    // is paused behind another screen; a plain copy, nothing is redrawn)
    void RedrawLast(glm::ivec4 windowViewport);

    glm::ivec2 GetSize() const { return {mWidth, mHeight}; }

private:
    static GLuint MakeTexture(int width, int height, GLint internalFormat,
        GLenum format, GLenum type, GLint filter);

    void Composite(glm::ivec4 windowViewport);
    void CopyToWindow(glm::ivec4 windowViewport);

    int mWidth;
    int mHeight;
    int mSamples;
    bool mHasFrame{false};
    Effects mLastEffects{};

    // Multisampled image the scene is drawn into
    GLuint mSceneFbo{0};
    GLuint mSceneColor{0};
    GLuint mSceneDepth{0};
    // Resolved (single sample) colour and depth, read by the passes
    GLuint mResolveFbo{0};
    GLuint mColorTexture{0};
    GLuint mDepthTexture{0};
    // The finished picture, kept for showing it again while paused
    GLuint mFinalFbo{0};
    GLuint mFinalTexture{0};
    // God rays and ambient occlusion at half resolution
    GLuint mRaysFbo{0};
    GLuint mRaysTexture{0};
    GLuint mAoFbo{0};
    GLuint mAoTexture{0};
    int mHalfWidth;
    int mHalfHeight;

    GLuint mVao{0};
    ShaderProgramHandle mRaysShader;
    ShaderProgramHandle mAoShader;
    ShaderProgramHandle mCompositeShader;
    ShaderProgramHandle mCopyShader;
    GLuint mRaysSceneColor, mRaysSceneDepth, mRaysSunPosition, mRaysAspect, mRaysStrength;
    GLuint mAoSceneDepth, mAoProjection, mAoInverseProjection, mAoRadius, mAoMaxDistance;
    GLuint mCompositeSceneColor, mCompositeGodRays, mCompositeAo, mCompositeDepth,
        mCompositeAoTexel, mCompositeAoStrength, mCompositeSaturation, mCompositeContrast,
        mCompositeShadowTint, mCompositeHighlightTint, mCompositeExposure;
    GLuint mCopyPicture;
};

}
