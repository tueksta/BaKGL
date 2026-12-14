#pragma once

#include "com/logger.hpp"
#include "com/strongType.hpp"

#include <GL/glew.h>

#include <glm/glm.hpp>

#include <optional>
#include <string>
#include <vector>

using Float = StrongType<float, struct FloatTag>;

std::string ShaderTypeToString(GLenum shaderType);

class ShaderProgramHandle
{
public:
    ShaderProgramHandle(GLuint handle);
    ShaderProgramHandle& operator=(const ShaderProgramHandle&) = delete;
    ShaderProgramHandle(const ShaderProgramHandle&) = delete;
    ShaderProgramHandle& operator=(ShaderProgramHandle&& other) noexcept;
    ShaderProgramHandle(ShaderProgramHandle&& other) noexcept;
    ~ShaderProgramHandle();
    
    void UseProgramGL() const;

    static void SetUniform(GLuint id, const glm::mat4& value);

    static void SetUniform(GLuint id, int value);
    static void SetUniform(GLuint id, unsigned value);
    static void SetUniform(GLuint id, Float value);
    static void SetUniform(GLuint id, const glm::vec2& value);
    static void SetUniform(GLuint id, const glm::vec3& value);
    static void SetUniform(GLuint id, const glm::vec4& value);
    
    GLuint GetUniformLocation(const std::string& name) const;
    GLuint GetHandle() const;

private:
    GLuint mHandle;
};

class ShaderProgram
{
public:
    ShaderProgram(
        const std::string& vertexShader,
        const std::string& fragmentShader);

    ShaderProgram(
        const std::string& vertexShader,
        const std::optional<std::string>& geometryShader,
        const std::string& fragmentShader);

    ShaderProgramHandle Compile();

    GLuint GetProgramId() const;

private:
    // A shader's text with its #include "file.glsl" lines replaced by the
    // files (each one once, nested includes allowed). #line directives keep
    // the line numbers of compile errors right: source string 0 is the
    // shader itself, the included files are numbered in mFiles' order.
    struct Source
    {
        std::string mText;
        std::vector<std::string> mFiles;
    };

    GLuint CompileShader(const std::string& shader, GLenum shaderType);

    Source LoadSource(const std::string& path);
    void AppendExpanded(
        const std::string& path,
        const std::string& directory,
        Source& source,
        int depth);

    std::optional<std::string> FindFile(const std::string& shaderPath);

    // The file's contents; resolvedPath: where it was found (empty for the
    // copies built into the program)
    std::string LoadFileContents(const std::string& path, std::string* resolvedPath = nullptr);


    std::string mVertexShader;
    std::optional<std::string> mGeometryShader;
    std::string mFragmentShader;

    GLuint mProgramId;

    const Logging::Logger& mLogger;
};
