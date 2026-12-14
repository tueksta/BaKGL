#include "graphics/guiRenderer.hpp"

#include "com/assert.hpp"

#include <GL/glew.h>

#include <cmath>

namespace Graphics {

// Tightly coupled with the GUI shader

GuiCamera::GuiCamera(
    float width,
    float height,
    float scale,
    const ShaderProgramHandle& shader)
:
    mWidth{width},
    mHeight{height},
    mScale{scale},
    mScaleMatrix{
        glm::scale(glm::mat4{1}, glm::vec3{scale, scale, 0})},
    mViewMatrix{
        glm::ortho(
            0.0f,
            width,
            height,
            0.0f,
            -1.0f,
            1.0f)},
    mModelMatrix{glm::mat4{1.0f}},
    mMVP{glm::mat4{1.0f}},
    mMvpMatrixId{shader.GetUniformLocation("MVP")},
    mModelMatrixId{shader.GetUniformLocation("M")},
    mViewMatrixId{shader.GetUniformLocation("V")}
{
}

void GuiCamera::CalculateMatrices()
{
    mScaleMatrix = glm::scale(
        glm::mat4{1},
        glm::vec3{mScale, mScale, 0});
    mViewMatrix = glm::ortho(
        0.0f,
        mWidth,
        mHeight,
        0.0f,
        -100.0f,
        100.0f);
}

void GuiCamera::BeginFrame()
{
    mViewScale = mViewMatrix * mScaleMatrix;
    ShaderProgramHandle::SetUniform(mViewMatrixId, mViewMatrix);
}

void GuiCamera::UpdateModelViewMatrix(const glm::mat4& modelMatrix)
{
    mModelMatrix = modelMatrix;
    mMVP = mViewScale * mModelMatrix;

    ShaderProgramHandle::SetUniform(mMvpMatrixId  , mMVP);
    ShaderProgramHandle::SetUniform(mModelMatrixId, mModelMatrix);
}

void GuiCamera::ScissorRegion(glm::vec2 topLeft, glm::vec2 dimensions)
{
    // Bottom in terms of glScissor is going to be:
    // screenHeight - scaledBottom
    // Because we need to account for the bottom starting
    // at the height of the screen
    glScissor(
        topLeft.x * mScale * mPixelRatio,
        (mHeight - (topLeft.y + dimensions.y)*mScale) * mPixelRatio,
        dimensions.x * mScale * mPixelRatio,
        dimensions.y * mScale * mPixelRatio);
    glEnable(GL_SCISSOR_TEST);
}

void GuiCamera::DisableScissor()
{
    glDisable(GL_SCISSOR_TEST);
}

GuiRenderer::GuiRenderer(
    float width,
    float height,
    float scale,
    SpriteManager& spriteManager)
:
    mShader{ShaderProgram{vertexShader, fragmentShader}.Compile()},
    mSpriteManager{spriteManager},
    mDimensions{width, height, scale},
    mCamera{
        width,
        height,
        scale,
        mShader
    },
    mBlockColorId{mShader.GetUniformLocation("blockColor")},
    mColorModeId{mShader.GetUniformLocation("colorMode")},
    mRenderCalls{0},
    mLogger{Logging::LogState::GetLogger("GuiRenderer")}
{}

void GuiRenderer::SetPixelRatio(float pixelRatio)
{
    mPixelRatio = pixelRatio;
    mCamera.mPixelRatio = pixelRatio;
}

void GuiRenderer::RenderGui(
    Graphics::IGuiElement* element)
{
    glViewport(
        0,
        0,
        static_cast<GLsizei>(mDimensions.x * mPixelRatio),
        static_cast<GLsizei>(mDimensions.y * mPixelRatio));
    glDisable(GL_DEPTH_TEST);
    mShader.UseProgramGL();
    mCamera.BeginFrame();
    // Something else may have changed these between frames
    mLastColorMode = -1;
    mLastBlockColor = glm::vec4{-1.0f};

    mRenderCalls = 0;
    mDrawCalls = 0;
    mLogger.Spam() << "Beginning Render\n";
    RenderGuiImpl(
        glm::vec3{0},
        element);
    mLogger.Spam() << "Rendered Gui, Elements: " << mRenderCalls
        << " Draws: " << mDrawCalls << "\n";
    mSpriteManager.DeactivateSpriteSheet();
    glEnable(GL_DEPTH_TEST);
}

void GuiRenderer::RenderGuiImpl(
    glm::vec2 translate,
    Graphics::IGuiElement* element)
{
    mRenderCalls++;
    ASSERT(element);
    // Formatting every element costs time even when nothing is printed
    if (Logging::LogState::IsEnabled(Logging::LogLevel::Spam))
    {
        mLogger.Spam() << "Rendering GUI Element: [0x" << std::hex
            << element << std::dec << "] " << *element << "\n";
    }

    const auto& di = element->GetDrawInfo();
    const auto& pi = element->GetPositionInfo();

    auto finalPos = translate + pi.mPosition;

    if (di.mDrawMode == DrawMode::ClipRegion)
    {
        mCamera.ScissorRegion(
            finalPos,
            pi.mDimensions);
    }
    else if (IsVisible(di, pi))
    {
        mSpriteManager.ActivateSpriteSheet(di.mSpriteSheet);

        // The same translate * rotate * scale matrix as before, built
        // directly. (The rotation is the transpose of glm::rotate's, so it
        // turns the other way; that is what the old FIXME was about.)
        auto modelMatrix = glm::mat4{1.0f};
        if (pi.mRotation == 0.0f)
        {
            modelMatrix[0][0] = pi.mDimensions.x;
            modelMatrix[1][1] = pi.mDimensions.y;
        }
        else
        {
            const auto c = std::cos(pi.mRotation);
            const auto s = std::sin(pi.mRotation);
            modelMatrix[0] = glm::vec4{c, -s, 0, 0} * pi.mDimensions.x;
            modelMatrix[1] = glm::vec4{s, c, 0, 0} * pi.mDimensions.y;
        }
        modelMatrix[2][2] = 0.0f;
        modelMatrix[3] = glm::vec4{finalPos, 0, 1};

        const auto& sprites = mSpriteManager.GetSpriteSheet(di.mSpriteSheet);
        const auto object = di.mDrawMode == DrawMode::Sprite
            ? sprites.Get(di.mTexture.mValue)
            : sprites.GetRect();
            
        Draw(
            modelMatrix,
            di.mColorMode,
            di.mColor,
            di.mTexture,
            object);
    }

    for (auto* elem : element->GetChildren())
        RenderGuiImpl(
            pi.mChildrenRelative
                ? finalPos
                : translate,
            elem);

    if (di.mDrawMode == DrawMode::ClipRegion)
        mCamera.DisableScissor();
}

bool GuiRenderer::IsVisible(const DrawInfo& di, const PositionInfo& pi)
{
    // Empty elements, and fully transparent solid blocks (containers),
    // draw no pixels
    if (pi.mDimensions.x == 0.0f || pi.mDimensions.y == 0.0f)
        return false;
    if (di.mColorMode == ColorMode::SolidColor && di.mColor.a <= 0.0f)
        return false;
    return true;
}

void GuiRenderer::Draw(
    const glm::mat4& modelMatrix,
    ColorMode colorMode,
    const glm::vec4& blockColor,
    TextureIndex texture,
    std::tuple<unsigned, unsigned> object)
{
    mDrawCalls++;
    mCamera.UpdateModelViewMatrix(modelMatrix);

    if (static_cast<int>(colorMode) != mLastColorMode)
    {
        mLastColorMode = static_cast<int>(colorMode);
        mShader.SetUniform(mColorModeId, mLastColorMode);
    }
    if (blockColor != mLastBlockColor)
    {
        mLastBlockColor = blockColor;
        mShader.SetUniform(mBlockColorId, blockColor);
    }

    const auto [offset, length] = object;

    glDrawElementsBaseVertex(
        GL_TRIANGLES,
        length,
        GL_UNSIGNED_INT,
        (void*) (offset * sizeof(GLuint)),
        offset
    );
}

}
