#include "graphics/meshObject.hpp"

#include "graphics/sphere.hpp"

#include <array>
#include <cmath>

namespace Graphics {

MeshObject SphereToMeshObject(const Sphere& sphere, glm::vec4 color)
{
    std::vector<glm::vec3> vertices{};
    std::vector<glm::vec3> normals{};
    std::vector<glm::vec4> colors{};
    std::vector<glm::vec3> textureCoords{};
    std::vector<float> textureBlends{};
    std::vector<unsigned> indices{};

    auto sVertices = sphere.getVertices();
    auto sNormals  = sphere.getNormals();
    auto sIndices = sphere.getIndices();

    for (unsigned i = 0; i < sphere.getIndexCount(); i++)
    {
        indices.emplace_back(i);
        vertices.emplace_back(
            sVertices[sIndices[i] * 3], 
            sVertices[sIndices[i] * 3 + 1], 
            sVertices[sIndices[i] * 3 + 2]);
        normals.emplace_back(
            sNormals[sIndices[i] * 3], 
            sNormals[sIndices[i] * 3 + 1], 
            sNormals[sIndices[i] * 3 + 2]);
        colors.emplace_back(color);
        textureCoords.emplace_back(0,0,0);
        textureBlends.emplace_back(0);

    }

    return MeshObject{
        vertices,
        normals,
        colors,
        textureCoords,
        textureBlends,
        indices};
}

namespace {

// A point of a triangle by its barycentric weights
using Weights = glm::vec3;

// Keeps the part of the polygon where side(position) >= 0
std::vector<Weights> Clip(
    const std::vector<Weights>& polygon,
    const std::array<glm::vec2, 3>& corners,
    glm::vec2 axis,
    float offset)
{
    const auto Side = [&](const Weights& w){
        const auto p = w.x * corners[0] + w.y * corners[1] + w.z * corners[2];
        return glm::dot(p, axis) - offset; };
    std::vector<Weights> result{};
    for (std::size_t i = 0; i < polygon.size(); i++)
    {
        const auto& a = polygon[i];
        const auto& b = polygon[(i + 1) % polygon.size()];
        const auto sa = Side(a);
        const auto sb = Side(b);
        if (sa >= 0) result.emplace_back(a);
        if ((sa >= 0) != (sb >= 0))
            result.emplace_back(a + (b - a) * (sa / (sa - sb)));
    }
    return result;
}

}

MeshObject SplitOnGrid(const MeshObject& mesh, float layer, float cellSize)
{
    return SplitOnGrid(
        mesh,
        [&](const std::array<unsigned, 3>& corner){
            return std::abs(mesh.mTextureCoords[corner[0]].z - layer) < 0.5f; },
        cellSize);
}

MeshObject SplitOnGrid(
    const MeshObject& mesh,
    const std::function<bool(const std::array<unsigned, 3>&)>& split,
    float cellSize)
{
    std::vector<glm::vec3> vertices{};
    std::vector<glm::vec3> normals{};
    std::vector<glm::vec4> colors{};
    std::vector<glm::vec3> textureCoords{};
    std::vector<float> textureBlends{};

    const auto Emit = [&](std::array<unsigned, 3> corner, const Weights& w)
    {
        const auto Mix = [&](const auto& values){
            return w.x * values[corner[0]] + w.y * values[corner[1]] + w.z * values[corner[2]]; };
        vertices.emplace_back(Mix(mesh.mVertices));
        normals.emplace_back(Mix(mesh.mNormals));
        colors.emplace_back(Mix(mesh.mColors));
        textureCoords.emplace_back(Mix(mesh.mTextureCoords));
        textureBlends.emplace_back(Mix(mesh.mTextureBlends));
    };

    for (std::size_t i = 0; i + 2 < mesh.mIndices.size(); i += 3)
    {
        const std::array<unsigned, 3> corner{
            mesh.mIndices[i], mesh.mIndices[i + 1], mesh.mIndices[i + 2]};
        const std::array<glm::vec2, 3> flat{
            glm::vec2{mesh.mVertices[corner[0]].x, mesh.mVertices[corner[0]].z},
            glm::vec2{mesh.mVertices[corner[1]].x, mesh.mVertices[corner[1]].z},
            glm::vec2{mesh.mVertices[corner[2]].x, mesh.mVertices[corner[2]].z}};
        const auto e1 = flat[1] - flat[0];
        const auto e2 = flat[2] - flat[0];
        const auto area = 0.5f * std::abs(e1.x * e2.y - e1.y * e2.x);
        if (!split(corner) || area < 1e-4f)
        {
            for (unsigned k = 0; k < 3; k++)
                Emit(corner, Weights{k == 0, k == 1, k == 2});
            continue;
        }
        const auto lo = glm::floor(glm::min(glm::min(flat[0], flat[1]), flat[2]) / cellSize);
        const auto hi = glm::floor(glm::max(glm::max(flat[0], flat[1]), flat[2]) / cellSize);
        for (auto cx = lo.x; cx <= hi.x; cx++)
        {
            for (auto cz = lo.y; cz <= hi.y; cz++)
            {
                std::vector<Weights> polygon{Weights{1, 0, 0}, Weights{0, 1, 0}, Weights{0, 0, 1}};
                polygon = Clip(polygon, flat, {1, 0}, cx * cellSize);
                polygon = Clip(polygon, flat, {-1, 0}, -(cx + 1) * cellSize);
                polygon = Clip(polygon, flat, {0, 1}, cz * cellSize);
                polygon = Clip(polygon, flat, {0, -1}, -(cz + 1) * cellSize);
                // A fan, keeping the face's winding
                for (std::size_t k = 1; k + 1 < polygon.size(); k++)
                {
                    Emit(corner, polygon[0]);
                    Emit(corner, polygon[k]);
                    Emit(corner, polygon[k + 1]);
                }
            }
        }
    }

    std::vector<unsigned> indices(vertices.size());
    for (unsigned i = 0; i < indices.size(); i++) indices[i] = i;
    return MeshObject{vertices, normals, colors, textureCoords, textureBlends, indices};
}

}
