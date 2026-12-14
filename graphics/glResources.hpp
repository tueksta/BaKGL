#pragma once

// Small helpers for raw OpenGL objects and state:
//  - GLObject: owns one texture, framebuffer, renderbuffer, vertex array or
//    buffer
//    and deletes it when it goes (movable, not copyable)
//  - MakeTexture2D / MakeColorFramebuffer: the usual set up in one call
//  - ScopedFramebuffer, ScopedCapability: put GL state back at the end of
//    a scope, for passes drawn in the middle of another pass

#include "com/logger.hpp"

#include <GL/glew.h>

#include <array>
#include <utility>

namespace Graphics {

enum class GLObjectType
{
    Texture,
    Framebuffer,
    Renderbuffer,
    VertexArray,
    Buffer
};

template <GLObjectType Type>
class GLObject
{
public:
    GLObject() = default;

    // A new object (glGen*)
    static GLObject Create()
    {
        auto object = GLObject{};
        switch (Type)
        {
        case GLObjectType::Texture: glGenTextures(1, &object.mId); break;
        case GLObjectType::Framebuffer: glGenFramebuffers(1, &object.mId); break;
        case GLObjectType::Renderbuffer: glGenRenderbuffers(1, &object.mId); break;
        case GLObjectType::VertexArray: glGenVertexArrays(1, &object.mId); break;
        case GLObjectType::Buffer: glGenBuffers(1, &object.mId); break;
        }
        return object;
    }

    GLObject(const GLObject&) = delete;
    GLObject& operator=(const GLObject&) = delete;

    GLObject(GLObject&& other) noexcept
    :
        mId{std::exchange(other.mId, 0)}
    {}

    GLObject& operator=(GLObject&& other) noexcept
    {
        if (this != &other)
        {
            Reset();
            mId = std::exchange(other.mId, 0);
        }
        return *this;
    }

    ~GLObject() { Reset(); }

    GLuint Get() const { return mId; }
    explicit operator bool() const { return mId != 0; }

    void Reset()
    {
        if (mId == 0) return;
        switch (Type)
        {
        case GLObjectType::Texture: glDeleteTextures(1, &mId); break;
        case GLObjectType::Framebuffer: glDeleteFramebuffers(1, &mId); break;
        case GLObjectType::Renderbuffer: glDeleteRenderbuffers(1, &mId); break;
        case GLObjectType::VertexArray: glDeleteVertexArrays(1, &mId); break;
        case GLObjectType::Buffer: glDeleteBuffers(1, &mId); break;
        }
        mId = 0;
    }

private:
    GLuint mId{0};
};

using GLTexture = GLObject<GLObjectType::Texture>;
using GLFramebuffer = GLObject<GLObjectType::Framebuffer>;
using GLRenderbuffer = GLObject<GLObjectType::Renderbuffer>;
using GLVertexArray = GLObject<GLObjectType::VertexArray>;
using GLBufferObject = GLObject<GLObjectType::Buffer>;

// A 2D texture without mip maps, clamped at the edges
inline GLTexture MakeTexture2D(int width, int height, GLint internalFormat,
    GLenum format, GLenum type, GLint filter)
{
    auto texture = GLTexture::Create();
    glBindTexture(GL_TEXTURE_2D, texture.Get());
    glTexImage2D(GL_TEXTURE_2D, 0, internalFormat, width, height, 0, format, type, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, 0);
    return texture;
}

// Logs an error if the bound framebuffer cannot be drawn into
inline void CheckFramebuffer(const char* name)
{
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        Logging::LogError("Graphics") << name << " framebuffer incomplete\n";
}

// A framebuffer drawing into a colour texture (and a depth texture, if
// given); leaves no framebuffer bound
inline GLFramebuffer MakeColorFramebuffer(const char* name, GLuint color, GLuint depth = 0)
{
    auto framebuffer = GLFramebuffer::Create();
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer.Get());
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, color, 0);
    if (depth != 0)
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depth, 0);
    CheckFramebuffer(name);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    return framebuffer;
}

// Puts back the bound framebuffer and the viewport at the end of the scope
class ScopedFramebuffer
{
public:
    ScopedFramebuffer()
    {
        glGetIntegerv(GL_FRAMEBUFFER_BINDING, &mFramebuffer);
        glGetIntegerv(GL_VIEWPORT, mViewport.data());
    }

    ~ScopedFramebuffer()
    {
        glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(mFramebuffer));
        glViewport(mViewport[0], mViewport[1], mViewport[2], mViewport[3]);
    }

    ScopedFramebuffer(const ScopedFramebuffer&) = delete;
    ScopedFramebuffer& operator=(const ScopedFramebuffer&) = delete;

private:
    GLint mFramebuffer{0};
    std::array<GLint, 4> mViewport{};
};

// Turns a capability (GL_DEPTH_TEST, GL_BLEND, ...) on or off for the
// scope, then back to how it was
class ScopedCapability
{
public:
    ScopedCapability(GLenum capability, bool enabled)
    :
        mCapability{capability},
        mWasEnabled{glIsEnabled(capability) == GL_TRUE}
    {
        Set(enabled);
    }

    ~ScopedCapability() { Set(mWasEnabled); }

    ScopedCapability(const ScopedCapability&) = delete;
    ScopedCapability& operator=(const ScopedCapability&) = delete;

private:
    void Set(bool enabled)
    {
        if (enabled) glEnable(mCapability);
        else glDisable(mCapability);
    }

    GLenum mCapability;
    bool mWasEnabled;
};

}
