#include "graphics/inputHandler.hpp"

#include "com/assert.hpp"

#include <functional>

namespace Graphics {

namespace {
// Key bindings name letters (GLFW_KEY_Y means "the Y key"), but GLFW key
// codes are positions on a US keyboard. On a German keyboard the key
// labelled Y sits where the US Z is. These two helpers translate between
// the letter a binding means and the key that carries it on the current
// keyboard layout. Other keys are left as they are.

// The letter on a physical key, as a GLFW letter key code, or the key unchanged
int LetterOnKey(int key, int scancode)
{
    const char* name = glfwGetKeyName(key, scancode);
    if (name && name[0] != '\0' && name[1] == '\0')
    {
        const char c = name[0];
        if (c >= 'a' && c <= 'z') return GLFW_KEY_A + (c - 'a');
        if (c >= 'A' && c <= 'Z') return GLFW_KEY_A + (c - 'A');
    }
    return key;
}

// The physical key that carries a letter, or the key unchanged
int KeyForLetter(int letterKey)
{
    if (letterKey < GLFW_KEY_A || letterKey > GLFW_KEY_Z)
        return letterKey;
    for (int key = GLFW_KEY_A; key <= GLFW_KEY_Z; ++key)
    {
        if (LetterOnKey(key, 0) == letterKey)
            return key;
    }
    return letterKey;
}
}

InputHandler::InputHandler() noexcept
:
    mHandleInput{true},
    mKeyBindings{},
    mPressedKeyBindings{},
    mReleasedKeyBindings{},
    mCharacterCallback{},
    mMouseBindings{},
    mMouseMovedBinding{},
    mMouseScrolledBinding{}
{}

void InputHandler::BindMouseToWindow(GLFWwindow* window, InputHandler& handler)
{
    sHandler = &handler;
    glfwSetMouseButtonCallback(window, InputHandler::MouseAction);
    glfwSetCursorPosCallback(window, InputHandler::MouseMotionAction);
    glfwSetScrollCallback(window, InputHandler::MouseScrollAction);
}

void InputHandler::BindKeyboardToWindow(GLFWwindow* window, InputHandler& handler)
{
    sHandler = &handler;
    glfwSetCharCallback(window, InputHandler::CharacterAction);
    glfwSetKeyCallback(window, InputHandler::KeyboardAction);
}

void InputHandler::Bind(int key, KeyCallback&& callback)
{
    mKeyBindings.emplace(key, std::move(callback));
}

void InputHandler::BindPressed(int key, KeyCallback&& callback)
{
    mPressedKeyBindings.emplace(key, std::move(callback));
}

void InputHandler::BindReleased(int key, KeyCallback&& callback)
{
    mReleasedKeyBindings.emplace(key, std::move(callback));
}

void InputHandler::BindCharacter(CharacterCallback&& callback)
{
    mCharacterCallback = std::move(callback);
}

void InputHandler::BindMouse(int button, MouseCallback&& pressed, MouseCallback&& released)
{
    mMouseBindings.emplace(button,
        std::make_pair(
            std::move(pressed),
            std::move(released)));
}

void InputHandler::BindMouseMotion(MouseCallback&& moved)
{
    mMouseMovedBinding = std::move(moved);
}

void InputHandler::BindMouseScroll(MouseCallback&& scrolled)
{
    mMouseScrolledBinding = std::move(scrolled);
}

void InputHandler::HandleInput(GLFWwindow* window)
{
    if (mHandleInput)
    {
        for (const auto& keyVal : mKeyBindings)
        {
            if (glfwGetKey(window, KeyForLetter(keyVal.first)) == GLFW_PRESS)
            {
                std::invoke(keyVal.second);
            }
        }
    }
}

void InputHandler::HandleMouseCallback(GLFWwindow* window, int button, int action, int mods)
{
    if (mHandleInput)
    {
        const auto it = mMouseBindings.find(button);
        if (it != mMouseBindings.end())
        {
            if (action == GLFW_PRESS)
            {
                double pointerX, pointerY;
                glfwGetCursorPos(window, &pointerX, &pointerY);
                std::invoke(it->second.first, glm::vec2{pointerX, pointerY});
            }
            else if (action == GLFW_RELEASE)
            {
                double pointerX, pointerY;
                glfwGetCursorPos(window, &pointerX, &pointerY);
                std::invoke(it->second.second, glm::vec2{pointerX, pointerY});
            }
        }
    }
}

void InputHandler::HandleMouseMotionCallback(GLFWwindow* window, double xpos, double ypos)
{
    if (mMouseMovedBinding)
    {
        std::invoke(mMouseMovedBinding, glm::vec2{xpos, ypos});
    }
}

void InputHandler::HandleMouseScrollCallback(GLFWwindow* window, double xpos, double ypos)
{
    if (mMouseScrolledBinding)
    {
        std::invoke(mMouseScrolledBinding, glm::vec2{xpos, ypos});
    }
}

void InputHandler::HandleKeyboardCallback(GLFWwindow* window, int key, int scancode, int action, int mods)
{
    if (!mHandleInput)
    {
        return;
    }
    if (action == GLFW_PRESS)
    {
        mPressedModifiers = mods;
        if (const auto it = mPressedKeyBindings.find(LetterOnKey(key, scancode)); it != mPressedKeyBindings.end())
        {
            std::invoke(it->second);
        }
    }
    else if (action == GLFW_RELEASE)
    {
        if (const auto it = mReleasedKeyBindings.find(LetterOnKey(key, scancode)); it != mReleasedKeyBindings.end())
        {
            std::invoke(it->second);
        }
    }
}

void InputHandler::HandleCharacterCallback(GLFWwindow* window, unsigned character)
{
    if (mHandleInput)
    {
        if (mCharacterCallback)
        {
            mCharacterCallback(character & 0xff);
        }
    }
}

void InputHandler::HandleMouseInput(GLFWwindow* window)
{
    
    if (mHandleInput)
    {
        double pointerX, pointerY;
        glfwGetCursorPos(window, &pointerX, &pointerY);

        for (const auto& keyVal : mMouseBindings)
        {
            if (glfwGetMouseButton(window, keyVal.first) == GLFW_PRESS)
            {
                std::invoke(keyVal.second.first, glm::vec2{pointerX, pointerY});
            }
            if (glfwGetMouseButton(window, keyVal.first) == GLFW_RELEASE)
            {
                std::invoke(keyVal.second.second, glm::vec2{pointerX, pointerY});
            }
        }
    }
}

void InputHandler::MouseAction(GLFWwindow* window, int button, int action, int mods)
{
    ASSERT(sHandler);
    sHandler->HandleMouseCallback(window, button, action, mods);
}

void InputHandler::MouseMotionAction(GLFWwindow* window, double xpos, double ypos)
{
    ASSERT(sHandler);
    sHandler->HandleMouseMotionCallback(window, xpos, ypos);
}

void InputHandler::MouseScrollAction(GLFWwindow* window, double xpos, double ypos)
{
    ASSERT(sHandler);
    sHandler->HandleMouseScrollCallback(window, xpos, ypos);
}

void InputHandler::KeyboardAction(GLFWwindow* window, int key, int scancode, int action, int mods)
{
    ASSERT(sHandler);
    sHandler->HandleKeyboardCallback(window, key, scancode, action, mods);
}

void InputHandler::CharacterAction(GLFWwindow* window, unsigned character)
{
    ASSERT(sHandler);
    sHandler->HandleCharacterCallback(window, character);
}


InputHandler* InputHandler::sHandler = nullptr;

}
