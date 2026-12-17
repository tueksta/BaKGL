#include "graphics/meshObject.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <set>

namespace Graphics {

namespace {

constexpr float sWater = 5.0f;

// Triangles in the x z plane at height 0, all with one texture layer
MeshObject Mesh(const std::vector<glm::vec2>& corners, float layer)
{
    std::vector<glm::vec3> vertices{};
    std::vector<glm::vec3> textureCoords{};
    for (const auto& c : corners)
    {
        vertices.emplace_back(c.x, 0.0f, c.y);
        textureCoords.emplace_back(c.x / 10.0f, c.y / 10.0f, layer);
    }
    const auto n = vertices.size();
    std::vector<unsigned> indices(n);
    for (unsigned i = 0; i < n; i++) indices[i] = i;
    return MeshObject{vertices, std::vector<glm::vec3>(n, {0, 1, 0}),
        std::vector<glm::vec4>(n, {1, 1, 1, 1}), textureCoords,
        std::vector<float>(n, 1.0f), indices};
}

float Area(const MeshObject& mesh)
{
    float area = 0;
    for (std::size_t i = 0; i + 2 < mesh.mVertices.size(); i += 3)
    {
        const auto a = mesh.mVertices[i + 1] - mesh.mVertices[i];
        const auto b = mesh.mVertices[i + 2] - mesh.mVertices[i];
        area += 0.5f * std::abs(a.x * b.z - a.z * b.x);
    }
    return area;
}

}

TEST(SplitOnGridTest, CutsWaterIntoCellsKeepingItsAreaAndTexture)
{
    const auto mesh = SplitOnGrid(Mesh({{0, 0}, {10, 0}, {10, 10}}, sWater), sWater, 4.0f);
    EXPECT_NEAR(Area(mesh), 50.0f, 1e-3f);
    EXPECT_GT(mesh.mVertices.size(), 3u * 9u);
    for (std::size_t i = 0; i + 2 < mesh.mVertices.size(); i += 3)
    {
        // Each triangle within one cell
        const auto centre = (mesh.mVertices[i] + mesh.mVertices[i + 1] + mesh.mVertices[i + 2]) / 3.0f;
        for (unsigned k = 0; k < 3; k++)
        {
            const auto& v = mesh.mVertices[i + k];
            EXPECT_GE(v.x, std::floor(centre.x / 4.0f) * 4.0f - 1e-3f);
            EXPECT_LE(v.x, std::floor(centre.x / 4.0f) * 4.0f + 4.0f + 1e-3f);
            // Texture coordinates follow the position
            EXPECT_NEAR(mesh.mTextureCoords[i + k].x, v.x / 10.0f, 1e-4f);
            EXPECT_FLOAT_EQ(mesh.mTextureCoords[i + k].z, sWater);
        }
    }
    EXPECT_EQ(mesh.mIndices.size(), mesh.mVertices.size());
}

TEST(SplitOnGridTest, LeavesOtherFacesAlone)
{
    const auto mesh = SplitOnGrid(Mesh({{0, 0}, {10, 0}, {10, 10}}, 2.0f), sWater, 4.0f);
    EXPECT_EQ(mesh.mVertices.size(), 3u);
}

TEST(SplitOnGridTest, NeighboursAreCutAtTheSamePointsAlongTheirEdge)
{
    // Two triangles sharing the diagonal (0,0)-(10,10)
    const auto mesh = SplitOnGrid(
        Mesh({{0, 0}, {10, 0}, {10, 10}, {0, 0}, {10, 10}, {0, 10}}, sWater), sWater, 4.0f);
    // Points on the diagonal, from each side
    std::set<std::pair<int, int>> below{};
    std::set<std::pair<int, int>> above{};
    for (const auto& v : mesh.mVertices)
    {
        if (std::abs(v.x - v.z) > 1e-3f) continue;
        const auto key = std::make_pair(
            static_cast<int>(std::lround(v.x * 1000)), static_cast<int>(std::lround(v.z * 1000)));
        below.emplace(key);
    }
    // Each side alone
    const auto lower = SplitOnGrid(Mesh({{0, 0}, {10, 0}, {10, 10}}, sWater), sWater, 4.0f);
    const auto upper = SplitOnGrid(Mesh({{0, 0}, {10, 10}, {0, 10}}, sWater), sWater, 4.0f);
    const auto OnDiagonal = [](const MeshObject& m){
        std::set<std::pair<int, int>> points{};
        for (const auto& v : m.mVertices)
            if (std::abs(v.x - v.z) < 1e-3f)
                points.emplace(std::lround(v.x * 1000), std::lround(v.z * 1000));
        return points; };
    EXPECT_EQ(OnDiagonal(lower), OnDiagonal(upper));
    EXPECT_EQ(OnDiagonal(lower), below);
}

}

#include "graphics/waterNoise.hpp"

namespace Graphics {

TEST(WaterNoiseTest, RepeatsSeamlesslyAndStoresItsSlope)
{
    constexpr unsigned size = 64;
    constexpr unsigned cells = 16;
    const auto texels = WaterNoiseTexels(size, cells);
    ASSERT_EQ(texels.size(), size * size * 4);
    const auto Value = [&](unsigned i, unsigned j){
        return texels[((j % size) * size + (i % size)) * 4] / 255.0f; };
    const auto Slope = [&](unsigned i, unsigned j, unsigned k){
        return (texels[((j % size) * size + (i % size)) * 4 + k] / 255.0f * 2.0f - 1.0f)
            * sWaterNoiseSlopeRange; };
    const auto perTexel = static_cast<float>(cells) / size;
    float steps = 0;
    float wraps = 0;
    for (unsigned j = 0; j < size; j++)
    {
        // Across the seam no bigger a step than elsewhere
        wraps = std::max(wraps, std::abs(Value(0, j) - Value(size - 1, j)));
        for (unsigned i = 1; i < size; i++)
            steps = std::max(steps, std::abs(Value(i, j) - Value(i - 1, j)));
        for (unsigned i = 1; i + 1 < size; i++)
        {
            // The stored slope matches the values' change
            const auto measured = (Value(i + 1, j) - Value(i - 1, j)) / (2.0f * perTexel);
            EXPECT_NEAR(Slope(i, j, 1), measured, 0.2f);
        }
    }
    EXPECT_LE(wraps, steps + 1e-3f);
}

}
