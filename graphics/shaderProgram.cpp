#include "graphics/shaderProgram.hpp"

#include "shaders/shaders.hpp"

#include "com/path.hpp"

#include <glm/gtc/type_ptr.hpp>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <regex>
#include <sstream>

namespace {
static const std::vector<std::filesystem::path> sSearchPaths{
    ".shaders",
    "shaders",
    std::filesystem::path{"bak"} / "shaders",
    "C:/Users/xavieran/source/repos/xavieran/BaKGL/shaders"
};

auto MakeSearchPath(std::filesystem::path aPath)
{
    const auto home = GetHomeDirectory();
    auto fullPath = std::filesystem::path{home} / aPath;
    return fullPath;
}
}

std::string ShaderTypeToString(GLenum shaderType)
{
    switch (shaderType)
    {
    case GL_VERTEX_SHADER: return "VertexShader";
    case GL_GEOMETRY_SHADER: return "GeometryShader";
    case GL_FRAGMENT_SHADER: return "FragmentShader";
    default: return "UnknownShader";
    }
}

ShaderProgramHandle::ShaderProgramHandle(GLuint handle)
:
    mHandle{handle}
{}

ShaderProgramHandle& ShaderProgramHandle::operator=(ShaderProgramHandle&& other) noexcept
{
    if (this != &other)
    {
        // The program this handle had is no longer used
        glDeleteProgram(mHandle);
        mHandle = other.mHandle;
        other.mHandle = 0;
    }
    return *this;
}

ShaderProgramHandle::ShaderProgramHandle(ShaderProgramHandle&& other) noexcept
{
    mHandle = other.mHandle;
    other.mHandle = 0;
}

void ShaderProgramHandle::UseProgramGL() const
{
    glUseProgram(GetHandle());
}

void ShaderProgramHandle::SetUniform(GLuint id, const glm::mat4& value)
{
    glUniformMatrix4fv(id, 1, GL_FALSE, glm::value_ptr(value));
}

void ShaderProgramHandle::SetUniform(GLuint id, int value)
{
    glUniform1i(id, value);
}

void ShaderProgramHandle::SetUniform(GLuint id, unsigned value)
{
    glUniform1ui(id, value);
}

void ShaderProgramHandle::SetUniform(GLuint id, Float value)
{
    glUniform1f(id, value.mValue);
}
void ShaderProgramHandle::SetUniform(GLuint id, const glm::vec2& value)
{
    glUniform2f(id, value.x, value.y);
}

void ShaderProgramHandle::SetUniform(GLuint id, const glm::vec3& value)
{
    glUniform3f(id, value.x, value.y, value.z);
}

void ShaderProgramHandle::SetUniform(GLuint id, const glm::vec4& value)
{
    glUniform4f(id, value.r, value.g, value.b, value.a);
}

ShaderProgramHandle::~ShaderProgramHandle()
{
    glDeleteProgram(mHandle);
    mHandle = 0;
}

GLuint ShaderProgramHandle::GetUniformLocation(const std::string& name) const
{
    return glGetUniformLocation(
        mHandle,
        name.c_str());
}

GLuint ShaderProgramHandle::GetHandle() const
{
    return mHandle;
}

ShaderProgram::ShaderProgram(
    const std::string& vertexShader,
    const std::string& fragmentShader)
:
    ShaderProgram(
        vertexShader,
        std::optional<std::string>{},
        fragmentShader)
{}

ShaderProgram::ShaderProgram(
    const std::string& vertexShader,
    const std::optional<std::string>& geometryShader,
    const std::string& fragmentShader)
:
    mVertexShader{vertexShader},
    mGeometryShader{geometryShader},
    mFragmentShader{fragmentShader},
    mProgramId{0},
    mLogger{Logging::LogState::GetLogger("ShaderProgram")}
{}

ShaderProgramHandle ShaderProgram::Compile()
{
    std::vector<GLuint> shaders{};
    shaders.emplace_back(CompileShader(mVertexShader, GL_VERTEX_SHADER));
    if (mGeometryShader)
        shaders.emplace_back(CompileShader(*mGeometryShader, GL_GEOMETRY_SHADER));
    shaders.emplace_back(CompileShader(mFragmentShader, GL_FRAGMENT_SHADER));



    GLuint programId = glCreateProgram();
    mLogger.Debug() << "Linking shader program: " << mVertexShader 
        << " with Id: " << programId << "\n";
    for (auto shaderId : shaders)
        glAttachShader(programId, shaderId);

    glLinkProgram(programId);
    
    GLint result = GL_FALSE;
    int infoLogLength = 0;
    glGetProgramiv(programId, GL_LINK_STATUS, &result);
    glGetProgramiv(programId, GL_INFO_LOG_LENGTH, &infoLogLength);

    if (infoLogLength > 0 || result == GL_FALSE)
    {
        std::vector<char> programErrorMessage(infoLogLength + 1);
        glGetProgramInfoLog(programId, infoLogLength, NULL, &programErrorMessage[0]);
        mLogger.Error() << "ProgramErrorMessage: " << &programErrorMessage[0] << std::endl;
        throw std::runtime_error("Could not link shader program");
    }

    for (auto shaderId : shaders)
    {
        glDetachShader(programId, shaderId);
        glDeleteShader(shaderId);
    }
    
    mProgramId = programId;

    return ShaderProgramHandle{programId};
}

GLuint ShaderProgram::GetProgramId() const
{
    return mProgramId;
}

GLuint ShaderProgram::CompileShader(const std::string& shader, GLenum shaderType)
{
    auto shaderId = glCreateShader(shaderType);

    GLint result = GL_FALSE;
    int infoLogLength = 0;
    const auto source = LoadSource(shader);
    char const* shaderSrc = source.mText.c_str();
    glShaderSource(shaderId, 1, &shaderSrc, nullptr);
    glCompileShader(shaderId);

    glGetShaderiv(shaderId, GL_COMPILE_STATUS, &result);
    glGetShaderiv(shaderId, GL_INFO_LOG_LENGTH, &infoLogLength);

    if (infoLogLength > 1 || result == GL_FALSE)
    {
        std::vector<char> shaderErrorMessage(infoLogLength + 1);
        glGetShaderInfoLog(shaderId, infoLogLength, NULL, &shaderErrorMessage[0]);
        // Errors name the file by number (the "0:" in "ERROR: 0:12")
        auto files = std::stringstream{};
        files << "0 = " << shader;
        for (std::size_t i = 0; i < source.mFiles.size(); ++i)
            files << ", " << (i + 1) << " = " << source.mFiles[i];
        auto& log = result == GL_FALSE ? mLogger.Error() : mLogger.Warn();
        log << ShaderTypeToString(shaderType) << " " << shader << " (files: "
            << files.str() << "): " << &shaderErrorMessage[0] << std::endl;
        if (result == GL_FALSE)
        {
            glDeleteShader(shaderId);
            throw std::runtime_error("Could not compile shader " + shader);
        }
    }

    return shaderId;
}

ShaderProgram::Source ShaderProgram::LoadSource(const std::string& path)
{
    auto source = Source{};
    AppendExpanded(path, "", source, 0);
    return source;
}

void ShaderProgram::AppendExpanded(
    const std::string& path,
    const std::string& directory,
    Source& source,
    int depth)
{
    static constexpr int sMaxIncludeDepth = 8;
    if (depth > sMaxIncludeDepth)
        throw std::runtime_error{"Shader includes nested too deeply at " + path};

    // Included files are looked for next to the file that includes them
    // first (compile_shaders passes full paths), then like any shader
    auto resolved = std::string{};
    auto text = std::string{};
    const auto nextTo = std::filesystem::path{directory} / path;
    if (!directory.empty() && std::filesystem::exists(nextTo))
    {
        text = LoadFileContents(nextTo.string(), &resolved);
    }
    else
    {
        text = LoadFileContents(path, &resolved);
    }
    const auto ownDirectory = resolved.empty()
        ? std::string{}
        : std::filesystem::path{resolved}.parent_path().string();
    // This file's number in the #line directives
    const auto fileNumber = depth == 0 ? 0 : source.mFiles.size();

    static const auto includeLine = std::regex{R"re(^\s*#\s*include\s+"([^"]+)"\s*$)re"};
    auto lines = std::istringstream{text};
    auto line = std::string{};
    unsigned lineNumber = 0;
    while (std::getline(lines, line))
    {
        ++lineNumber;
        auto match = std::smatch{};
        if (!std::regex_match(line, match, includeLine))
        {
            source.mText += line;
            source.mText += '\n';
            continue;
        }

        const auto name = match[1].str();
        const bool seen = std::find(source.mFiles.begin(), source.mFiles.end(), name)
            != source.mFiles.end();
        if (!seen)
        {
            source.mFiles.emplace_back(name);
            source.mText += "#line 1 " + std::to_string(source.mFiles.size()) + "\n";
            AppendExpanded(name, ownDirectory, source, depth + 1);
        }
        // Back in this file, on the line after the #include
        source.mText += "#line " + std::to_string(lineNumber + 1)
            + " " + std::to_string(fileNumber) + "\n";
    }
}

std::optional<std::string> ShaderProgram::FindFile(const std::string& shaderPath)
{   
    for (const auto& searchPath : sSearchPaths)
    {
        const auto fullPath = MakeSearchPath(searchPath) / shaderPath;
        if (std::filesystem::exists(fullPath))
            return fullPath.string();
    }

    return std::nullopt;
}

std::string ShaderProgram::LoadFileContents(const std::string& path, std::string* resolvedPath)
{
    auto fullPath = FindFile(path);
    if (resolvedPath)
        *resolvedPath = fullPath.value_or("");
    if (!fullPath)
    {
        auto contents = Shaders::GetFile(path);
        if (contents)
        {
            Logging::LogInfo(__FUNCTION__) << "Loaded precompiled shader contents for file: " << path << "\n";
            return *contents;
        }

        std::stringstream err{};
        err << "Could not find shader file ["
            << path << "] in shader search directories [";
        std::string c = "";
        for (const auto& path : sSearchPaths)
        {
            err << c << MakeSearchPath(path).string();
            c = ", ";
        }
        err << "]\n";
        err << "Please place or link the files in BaKGL/shaders in the search path.";
        throw std::runtime_error{err.str()};
    }

    std::ifstream in{};
    in.open(*fullPath, std::ios::in);

    if (!in.good())
    {
        std::stringstream err{};
        err << "Could not open file: " << *fullPath << std::endl;
        throw std::runtime_error{err.str()};
    }

    std::string contents{
        (std::istreambuf_iterator<char>(in)),
         std::istreambuf_iterator<char>()};

    in.close();

    return contents;
}
