#pragma once

#include "graphics/IGuiElement.hpp"
#include "graphics/shaderProgram.hpp"
#include "graphics/sprites.hpp"
#include "graphics/texture.hpp"
#include "graphics/types.hpp"

#include "com/logger.hpp"

namespace Graphics {

// Tightly coupled with the GUI shader

class GuiCamera
{
public:
    GuiCamera(
        float width,
        float height,
        float scale,
        const ShaderProgramHandle& shader);
    
    void CalculateMatrices();
    // Sets what stays the same for the whole GUI pass
    void BeginFrame();
    void UpdateModelViewMatrix(const glm::mat4& modelMatrix);

    void ScissorRegion(glm::vec2 topLeft, glm::vec2 dimensions);
    void DisableScissor();

//private:
    float mWidth;
    float mHeight;
    float mScale;
    float mPixelRatio{1.0f};

    glm::mat4 mScaleMatrix;
    glm::mat4 mViewMatrix;
    glm::mat4 mModelMatrix;

    glm::mat4 mMVP;
    glm::mat4 mViewScale{1.0f};

    GLuint mMvpMatrixId;
    GLuint mModelMatrixId;
    GLuint mViewMatrixId;

};

class GuiRenderer
{
public:

    static constexpr auto vertexShader   = "gui.vert.glsl";
    static constexpr auto fragmentShader = "gui.frag.glsl";

    GuiRenderer(
        float width,
        float height,
        float scale,
        SpriteManager& spriteManager);

    void RenderGui(
        Graphics::IGuiElement* element);

    void SetPixelRatio(float pixelRatio);

//private:
    void RenderGuiImpl(
        glm::vec2 translate,
        Graphics::IGuiElement* element);
    
    static bool IsVisible(const DrawInfo& di, const PositionInfo& pi);

    void Draw(
        const glm::mat4& modelMatrix,
        ColorMode colorMode,
        const glm::vec4& blockColor,
        TextureIndex texture,
        std::tuple<unsigned, unsigned> object);

    ShaderProgramHandle mShader;
    SpriteManager& mSpriteManager;

    glm::vec3 mDimensions;
    float mPixelRatio{1.0f};
    GuiCamera mCamera;

    // These are straight from the shader...
    GLuint mBlockColorId;
    GLuint mColorModeId;

    unsigned mRenderCalls;
    unsigned mDrawCalls{0};

    // Last values sent to the shader, so unchanged ones are not sent again
    int mLastColorMode{-1};
    glm::vec4 mLastBlockColor{-1.0f};

    const Logging::Logger& mLogger;
};

}
