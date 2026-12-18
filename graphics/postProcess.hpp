#pragma once

#include "graphics/glResources.hpp"
#include "graphics/shaderProgram.hpp"

#include <GL/glew.h>
#include <glm/glm.hpp>

namespace Graphics {

// Post processing for the 3D view. The scene is drawn into an off-screen,
// multisampled image (same anti-aliasing as the window), resolved into
// colour and depth textures, and then drawn into the window by passes that
// can read the whole image: ambient occlusion, god rays and colour grading.
//
// The off-screen image can be larger than the visible 3D view by a margin
// on each side (drawn with a correspondingly wider view, see
// GetViewScale): the ambient occlusion and the god rays then see past the
// edges of the visible picture. Only the visible middle reaches the window.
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

    // width, height: the visible 3D view in pixels; margin: extra on each
    // side, as a share of the visible size (0: none)
    PostProcess(int width, int height, int samples, float margin);

    PostProcess(const PostProcess&) = delete;
    PostProcess& operator=(const PostProcess&) = delete;

    void BeginScene();
    void EndScene(const Effects& effects, glm::ivec4 windowViewport);

    // True once a scene has been drawn
    bool HasFrame() const { return mHasFrame; }
    // Copy the last finished picture into the window again (while the game
    // is paused behind another screen; a plain copy, nothing is redrawn)
    void RedrawLast(glm::ivec4 windowViewport);

    // The visible part as a share of the scene image, per axis: the camera's
    // projection is scaled by this to draw the wider view
    glm::vec2 GetViewScale() const;

private:
    void Composite(glm::ivec4 windowViewport);
    void CopyToWindow(glm::ivec4 windowViewport);

    int mVisibleWidth;
    int mVisibleHeight;
    int mMarginX;
    int mMarginY;
    // The scene image: visible size plus the margins
    int mWidth;
    int mHeight;
    int mSamples;
    bool mHasFrame{false};
    Effects mLastEffects{};

    int mHalfWidth;
    int mHalfHeight;

    // Multisampled image the scene is drawn into
    GLRenderbuffer mSceneColor;
    GLRenderbuffer mSceneDepth;
    GLRenderbuffer mSceneNormal;
    GLFramebuffer mSceneFbo;
    // Resolved (single sample) colour and depth, read by the passes
    GLTexture mColorTexture;
    GLTexture mDepthTexture;
    GLFramebuffer mResolveFbo;
    GLTexture mNormalTexture;
    GLFramebuffer mNormalResolveFbo;
    // God rays and ambient occlusion at half resolution
    GLTexture mRaysTexture;
    GLFramebuffer mRaysFbo;
    GLTexture mAoTexture;
    GLFramebuffer mAoFbo;
    // The finished picture, kept for showing it again while paused
    GLTexture mFinalTexture;
    GLFramebuffer mFinalFbo;

    GLVertexArray mVao;
    ShaderProgramHandle mRaysShader;
    ShaderProgramHandle mAoShader;
    ShaderProgramHandle mCompositeShader;
    ShaderProgramHandle mCopyShader;
    GLuint mRaysSceneColor, mRaysSceneDepth, mRaysSunPosition, mRaysAspect, mRaysStrength;
    GLuint mAoSceneDepth, mAoProjection, mAoInverseProjection, mAoRadius, mAoMaxDistance,
        mAoSceneNormal;
    GLuint mCompositeSceneColor, mCompositeGodRays, mCompositeAo, mCompositeDepth,
        mCompositeAoTexel, mCompositeAoStrength, mCompositeSaturation, mCompositeContrast,
        mCompositeShadowTint, mCompositeHighlightTint, mCompositeExposure,
        mCompositeViewRect;
    GLuint mCopyPicture;
};

}
