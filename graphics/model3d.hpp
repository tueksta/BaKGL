#pragma once

// 3D models from glTF binaries (.glb, e.g. exported from Blender), drawn
// instead of world sprites (see ModelOverrides).
//
// What is read: every mesh of the default scene with its node transforms,
// positions, normals, the first UV set, vertex colours, and per material
// the base colour (factor and texture), alpha mode MASK (cut-out, for leaf
// cards) and double sidedness. Animations, skins and the other PBR
// textures are ignored.

#include "graphics/glResources.hpp"

#include <glm/glm.hpp>

#include <filesystem>
#include <memory>
#include <span>
#include <vector>

namespace Graphics {

class Model3D
{
public:
    // Vertex attribute locations (model.vert.glsl, shadowModel.vert.glsl)
    static constexpr GLuint sPosition = 0;
    static constexpr GLuint sNormal = 1;
    static constexpr GLuint sUv = 2;
    static constexpr GLuint sColor = 3;
    static constexpr GLuint sInstance = 4;  // mat4: 4 to 7

    struct Primitive
    {
        GLVertexArray mVao;
        GLBufferObject mVertices;
        GLBufferObject mIndices;
        GLsizei mIndexCount{0};
        GLuint mTexture{0};             // 0: no texture (owned by the model)
        glm::vec4 mBaseColor{1.0f};
        float mAlphaCutoff{0.0f};       // > 0: cut out below this alpha
        bool mDoubleSided{false};
    };

    // Nothing if the file cannot be read (the reason is logged)
    static std::unique_ptr<Model3D> Load(const std::filesystem::path& file);

    const std::vector<Primitive>& GetPrimitives() const { return mPrimitives; }
    glm::vec3 GetMin() const { return mMin; }
    glm::vec3 GetMax() const { return mMax; }

    // Per instance model matrices, sent before drawing
    void SetInstances(std::span<const glm::mat4> instances);
    GLsizei GetInstanceCount() const { return mInstanceCount; }

private:
    Model3D() = default;

    std::vector<Primitive> mPrimitives;
    // Each texture once, however many primitives use it
    std::vector<GLTexture> mTextures;
    GLBufferObject mInstanceBuffer;
    GLsizei mInstanceCount{0};
    GLsizeiptr mInstanceCapacity{0};
    glm::vec3 mMin{0.0f};
    glm::vec3 mMax{0.0f};
};

}
