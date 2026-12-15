#include "graphics/model3d.hpp"

#include "com/logger.hpp"
#include "com/stb_image.h"

#define CGLTF_IMPLEMENTATION
#include <cgltf.h>

#include <glm/gtc/type_ptr.hpp>

#include <algorithm>
#include <cstddef>
#include <limits>
#include <map>
#include <utility>

namespace Graphics {

namespace {

struct Vertex
{
    glm::vec3 mPosition;
    glm::vec3 mNormal;
    glm::vec2 mUv;
    glm::vec4 mColor;
};

const auto& Log() { return Logging::LogState::GetLogger("Model3D"); }

const cgltf_accessor* FindAttribute(const cgltf_primitive& primitive, cgltf_attribute_type type)
{
    for (cgltf_size i = 0; i < primitive.attributes_count; ++i)
    {
        const auto& attribute = primitive.attributes[i];
        if (attribute.type == type && attribute.index == 0)
            return attribute.data;
    }
    return nullptr;
}

// RGBA8 texture with mip maps from an image in the file (or next to it)
GLTexture LoadTexture(const cgltf_texture& texture, const std::filesystem::path& folder)
{
    const auto* image = texture.image;
    if (image == nullptr) return {};
    int width = 0, height = 0, channels = 0;
    stbi_uc* pixels = nullptr;
    if (image->buffer_view)
    {
        const auto* view = image->buffer_view;
        const auto* data = static_cast<const stbi_uc*>(view->buffer->data) + view->offset;
        pixels = stbi_load_from_memory(data, static_cast<int>(view->size), &width, &height, &channels, 4);
    }
    else if (image->uri)
    {
        const auto path = (folder / image->uri).string();
        pixels = stbi_load(path.c_str(), &width, &height, &channels, 4);
    }
    if (pixels == nullptr)
    {
        Log().Error() << "Could not read a texture: " << stbi_failure_reason() << "\n";
        return {};
    }

    // glTF images start at the top, OpenGL textures at the bottom: the UVs
    // are flipped when the vertices are read instead
    auto result = GLTexture::Create();
    glBindTexture(GL_TEXTURE_2D, result.Get());
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    stbi_image_free(pixels);
    glGenerateMipmap(GL_TEXTURE_2D);
    const auto* sampler = texture.sampler;
    const bool nearest = sampler && sampler->mag_filter == 9728;    // NEAREST
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, nearest ? GL_NEAREST : GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER,
        nearest ? GL_NEAREST_MIPMAP_LINEAR : GL_LINEAR_MIPMAP_LINEAR);
    const auto wrap = [](cgltf_int mode){
        return mode == 33071 ? GL_CLAMP_TO_EDGE : mode == 33648 ? GL_MIRRORED_REPEAT : GL_REPEAT;
    };
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, sampler ? wrap(sampler->wrap_s) : GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, sampler ? wrap(sampler->wrap_t) : GL_REPEAT);
    glBindTexture(GL_TEXTURE_2D, 0);
    return result;
}

}

std::unique_ptr<Model3D> Model3D::Load(const std::filesystem::path& file)
{
    const auto name = file.string();
    auto options = cgltf_options{};
    cgltf_data* data = nullptr;
    if (cgltf_parse_file(&options, name.c_str(), &data) != cgltf_result_success)
    {
        Log().Error() << "Could not read " << name << "\n";
        return nullptr;
    }
    const auto release = [&]{ cgltf_free(data); };
    if (cgltf_load_buffers(&options, data, name.c_str()) != cgltf_result_success
        || cgltf_validate(data) != cgltf_result_success)
    {
        Log().Error() << "Invalid glTF file " << name << "\n";
        release();
        return nullptr;
    }

    auto model = std::unique_ptr<Model3D>{new Model3D{}};
    model->mInstanceBuffer = GLBufferObject::Create();
    model->mMin = glm::vec3{std::numeric_limits<float>::max()};
    model->mMax = glm::vec3{std::numeric_limits<float>::lowest()};

    // Each image (with its sampler) is loaded once: parts that share a
    // material, or materials that share an image, share one GL texture
    std::map<std::pair<const cgltf_image*, const cgltf_sampler*>, GLuint> textures;
    const auto GetTexture = [&](const cgltf_texture& texture) -> GLuint
    {
        const auto key = std::make_pair(texture.image, texture.sampler);
        if (const auto it = textures.find(key); it != textures.end())
            return it->second;
        auto loaded = LoadTexture(texture, file.parent_path());
        const auto id = loaded ? loaded.Get() : 0;
        if (loaded) model->mTextures.push_back(std::move(loaded));
        textures.emplace(key, id);
        return id;
    };

    const auto AddPrimitive = [&](const cgltf_primitive& primitive, const glm::mat4& transform)
    {
        if (primitive.type != cgltf_primitive_type_triangles) return;
        const auto* positions = FindAttribute(primitive, cgltf_attribute_type_position);
        if (positions == nullptr) return;
        const auto* normals = FindAttribute(primitive, cgltf_attribute_type_normal);
        const auto* uvs = FindAttribute(primitive, cgltf_attribute_type_texcoord);
        const auto* colors = FindAttribute(primitive, cgltf_attribute_type_color);
        const auto normalMatrix = glm::transpose(glm::inverse(glm::mat3{transform}));

        auto vertices = std::vector<Vertex>(positions->count);
        for (cgltf_size i = 0; i < positions->count; ++i)
        {
            auto& v = vertices[i];
            float p[4] = {0, 0, 0, 1};
            cgltf_accessor_read_float(positions, i, p, 3);
            v.mPosition = glm::vec3{transform * glm::vec4{p[0], p[1], p[2], 1.0f}};
            model->mMin = glm::min(model->mMin, v.mPosition);
            model->mMax = glm::max(model->mMax, v.mPosition);
            float n[3] = {0, 1, 0};
            if (normals) cgltf_accessor_read_float(normals, i, n, 3);
            v.mNormal = glm::normalize(normalMatrix * glm::vec3{n[0], n[1], n[2]});
            float t[2] = {0, 0};
            if (uvs) cgltf_accessor_read_float(uvs, i, t, 2);
            v.mUv = glm::vec2{t[0], 1.0f - t[1]};
            float c[4] = {1, 1, 1, 1};
            if (colors) cgltf_accessor_read_float(colors, i, c, colors->type == cgltf_type_vec3 ? 3 : 4);
            v.mColor = glm::vec4{c[0], c[1], c[2], c[3]};
        }
        auto indices = std::vector<GLuint>{};
        if (primitive.indices)
        {
            indices.resize(primitive.indices->count);
            for (cgltf_size i = 0; i < indices.size(); ++i)
                indices[i] = static_cast<GLuint>(cgltf_accessor_read_index(primitive.indices, i));
        }
        else
        {
            indices.resize(vertices.size());
            for (GLuint i = 0; i < indices.size(); ++i) indices[i] = i;
        }
        // Mirrored nodes turn the triangles inside out
        if (glm::determinant(glm::mat3{transform}) < 0.0f)
            for (std::size_t i = 0; i + 2 < indices.size(); i += 3)
                std::swap(indices[i + 1], indices[i + 2]);

        auto out = Primitive{};
        if (const auto* material = primitive.material)
        {
            const auto& pbr = material->pbr_metallic_roughness;
            out.mBaseColor = glm::make_vec4(pbr.base_color_factor);
            if (pbr.base_color_texture.texture)
                out.mTexture = GetTexture(*pbr.base_color_texture.texture);
            if (material->alpha_mode == cgltf_alpha_mode_mask)
                out.mAlphaCutoff = std::max(material->alpha_cutoff, 0.01f);
            else if (material->alpha_mode == cgltf_alpha_mode_blend)
                out.mAlphaCutoff = 0.5f;    // drawn as a cut-out
            out.mDoubleSided = material->double_sided;
        }

        out.mVao = GLVertexArray::Create();
        out.mVertices = GLBufferObject::Create();
        out.mIndices = GLBufferObject::Create();
        out.mIndexCount = static_cast<GLsizei>(indices.size());
        glBindVertexArray(out.mVao.Get());
        glBindBuffer(GL_ARRAY_BUFFER, out.mVertices.Get());
        glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(Vertex), vertices.data(), GL_STATIC_DRAW);
        const auto Attribute = [](GLuint location, GLint size, std::size_t offset){
            glEnableVertexAttribArray(location);
            glVertexAttribPointer(location, size, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                reinterpret_cast<const void*>(offset));
        };
        Attribute(sPosition, 3, offsetof(Vertex, mPosition));
        Attribute(sNormal, 3, offsetof(Vertex, mNormal));
        Attribute(sUv, 2, offsetof(Vertex, mUv));
        Attribute(sColor, 4, offsetof(Vertex, mColor));
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, out.mIndices.Get());
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(GLuint), indices.data(), GL_STATIC_DRAW);
        // One model matrix per instance
        glBindBuffer(GL_ARRAY_BUFFER, model->mInstanceBuffer.Get());
        for (GLuint column = 0; column < 4; ++column)
        {
            glEnableVertexAttribArray(sInstance + column);
            glVertexAttribPointer(sInstance + column, 4, GL_FLOAT, GL_FALSE, sizeof(glm::mat4),
                reinterpret_cast<const void*>(sizeof(glm::vec4) * column));
            glVertexAttribDivisor(sInstance + column, 1);
        }
        glBindVertexArray(0);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        model->mPrimitives.emplace_back(std::move(out));
    };

    const auto* scene = data->scene ? data->scene : (data->scenes_count ? &data->scenes[0] : nullptr);
    const auto Visit = [&](const auto& self, const cgltf_node* node) -> void
    {
        if (node->mesh)
        {
            float world[16];
            cgltf_node_transform_world(node, world);
            const auto transform = glm::make_mat4(world);
            for (cgltf_size i = 0; i < node->mesh->primitives_count; ++i)
                AddPrimitive(node->mesh->primitives[i], transform);
        }
        for (cgltf_size i = 0; i < node->children_count; ++i)
            self(self, node->children[i]);
    };
    if (scene)
    {
        for (cgltf_size i = 0; i < scene->nodes_count; ++i)
            Visit(Visit, scene->nodes[i]);
    }
    else
    {
        // No scene: every mesh as it is
        for (cgltf_size m = 0; m < data->meshes_count; ++m)
            for (cgltf_size i = 0; i < data->meshes[m].primitives_count; ++i)
                AddPrimitive(data->meshes[m].primitives[i], glm::mat4{1.0f});
    }
    release();

    if (model->mPrimitives.empty())
    {
        Log().Error() << "No triangles in " << name << "\n";
        return nullptr;
    }
    Log().Info() << "Loaded " << name << ": " << model->mPrimitives.size() << " parts, size "
        << (model->mMax.x - model->mMin.x) << " x " << (model->mMax.y - model->mMin.y)
        << " x " << (model->mMax.z - model->mMin.z) << "\n";
    return model;
}

void Model3D::SetInstances(std::span<const glm::mat4> instances)
{
    mInstanceCount = static_cast<GLsizei>(instances.size());
    if (instances.empty()) return;
    const auto bytes = static_cast<GLsizeiptr>(instances.size_bytes());
    glBindBuffer(GL_ARRAY_BUFFER, mInstanceBuffer.Get());
    if (bytes > mInstanceCapacity)
        mInstanceCapacity = std::max(bytes, mInstanceCapacity * 2);
    // A fresh store each time, so the GPU need not wait for the last
    // frame's draws to finish with the old one
    glBufferData(GL_ARRAY_BUFFER, mInstanceCapacity, nullptr, GL_STREAM_DRAW);
    glBufferSubData(GL_ARRAY_BUFFER, 0, bytes, instances.data());
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

}
