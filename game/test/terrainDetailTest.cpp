#include "graphics/terrainDetail.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <map>
#include <tuple>

namespace Graphics {
namespace {

// A square pyramid 40 wide and 20 high (model units = metres, scale 1),
// each face its own colour, as the game builds it, and a water triangle
MeshObject Pyramid(float waterLayer)
{
    std::vector<glm::vec3> v{}, n{}, t{};
    std::vector<glm::vec4> c{};
    std::vector<float> b{};
    std::vector<unsigned> i{};
    const glm::vec3 top{0, 20, 0};
    const std::array<glm::vec3, 4> base{
        glm::vec3{-20, 0, -20}, glm::vec3{20, 0, -20}, glm::vec3{20, 0, 20}, glm::vec3{-20, 0, 20}};
    const auto Add = [&](glm::vec3 p, glm::vec3 normal, glm::vec4 colour, float layer){
        v.push_back(p); n.push_back(normal); c.push_back(colour);
        t.push_back({0, 0, layer}); b.push_back(layer != 0.0f ? 1.0f : 0.0f); i.push_back(static_cast<unsigned>(i.size())); };
    for (unsigned k = 0; k < 4; k++)
    {
        const auto a = base[k];
        const auto d = base[(k + 1) % 4];
        auto normal = glm::normalize(glm::cross(d - a, top - a));
        if (normal.y < 0) normal = -normal;
        const glm::vec4 colour{0.2f * k, 0.5f, 0.3f, 1.0f};
        Add(a, normal, colour, 0); Add(d, normal, colour, 0); Add(top, normal, colour, 0);
    }
    Add({30, 0, 30}, {0, 1, 0}, {0, 0, 1, 1}, waterLayer);
    Add({40, 0, 30}, {0, 1, 0}, {0, 0, 1, 1}, waterLayer);
    Add({30, 0, 40}, {0, 1, 0}, {0, 0, 1, 1}, waterLayer);
    return MeshObject{v, n, c, t, b, i};
}

TEST(TerrainDetailTest, FinerWithItsFootInPlace)
{
    const auto mesh = Pyramid(9.0f);
    const auto hill = DetailHill(mesh, 1.0f, {9.0f});
    ASSERT_EQ(hill.mVertices.size() % 3, 0u);
    EXPECT_GT(hill.mVertices.size() / 3, 50u);
    unsigned water = 0;
    for (std::size_t k = 0; k < hill.mVertices.size(); k++)
    {
        if (std::abs(hill.mTextureCoords[k].z - 9.0f) < 0.5f)
        {
            // The water as it was
            water++;
            EXPECT_EQ(hill.mTextureBlends[k], 1.0f);
            continue;
        }
        EXPECT_EQ(hill.mTextureBlends[k], sTerrainMaterial);
        EXPECT_NEAR(glm::length(hill.mNormals[k]), 1.0f, 1e-3f);
        // The texture coordinates: the point in metres
        const auto& p = hill.mVertices[k];
        EXPECT_NEAR(hill.mTextureCoords[k].x, p.x, 1e-3f);
        EXPECT_NEAR(hill.mTextureCoords[k].y, p.z, 1e-3f);
        EXPECT_NEAR(hill.mTextureCoords[k].z, -1.0f - p.y, 1e-3f);
        // At the foot it does not move: it still meets the ground
        if (std::abs(p.y) < 1e-3f)
        {
            EXPECT_NEAR(std::max(std::abs(p.x), std::abs(p.z)), 20.0f, 1e-2f);
        }
        // One colour for the whole hill
        EXPECT_NEAR(hill.mColors[k].x, hill.mColors[0].x, 1e-4f);
    }
    EXPECT_EQ(water, 3u);
}

TEST(TerrainDetailTest, CutRidgeKeepsItsEdge)
{
    // Half a ridge, cut through at x = 0 where the next model of the range
    // goes on: along the cut it keeps the original's heights, so the two
    // still meet
    std::vector<glm::vec3> v{}, n{}, t{};
    std::vector<glm::vec4> c{};
    std::vector<float> b{};
    std::vector<unsigned> i{};
    const auto Face = [&](glm::vec3 p0, glm::vec3 p1, glm::vec3 p2){
        auto normal = glm::normalize(glm::cross(p1 - p0, p2 - p0));
        if (normal.y < 0) normal = -normal;
        for (const auto& p : {p0, p1, p2})
        {
            v.push_back(p); n.push_back(normal); c.push_back({0.3f, 0.5f, 0.3f, 1.0f});
            t.push_back({0, 0, 0}); b.push_back(0.0f); i.push_back(static_cast<unsigned>(i.size()));
        }
    };
    for (const float side : {-20.0f, 20.0f})
    {
        Face({-40, 0, side}, {0, 0, side}, {0, 20, 0});
        Face({-40, 0, side}, {0, 20, 0}, {-40, 20, 0});
    }
    const auto hill = DetailHill(MeshObject{v, n, c, t, b, i}, 1.0f, {9.0f});
    unsigned onCut = 0;
    for (const auto& p : hill.mVertices)
    {
        if (std::abs(p.x) > 1e-3f) continue;
        onCut++;
        EXPECT_NEAR(p.y, 20.0f - std::abs(p.z), 1e-2f) << p.z;
    }
    EXPECT_GT(onCut, 6u);
}

TEST(TerrainDetailTest, RockMeetsItsWaterfall)
{
    // A waterfall standing on one of the pyramid's edges: the rock along
    // that edge stays on it, so the water still meets the rock
    auto mesh = Pyramid(9.0f);
    const glm::vec3 a{20, 0, -20};
    const glm::vec3 top{0, 20, 0};
    for (const auto& p : {a, top, glm::vec3{20, 20, -20}})
    {
        mesh.mVertices.push_back(p);
        mesh.mNormals.push_back(glm::normalize(glm::vec3{1, 0, 1}));
        mesh.mColors.push_back({0, 0, 1, 1});
        mesh.mTextureCoords.push_back({0, 0, 7.0f});
        mesh.mTextureBlends.push_back(1.0f);
        mesh.mIndices.push_back(static_cast<unsigned>(mesh.mIndices.size()));
    }
    const auto hill = DetailHill(mesh, 1.0f, {9.0f, 7.0f});
    unsigned onEdge = 0;
    unsigned waterfall = 0;
    for (std::size_t k = 0; k < hill.mVertices.size(); k++)
    {
        const auto& p = hill.mVertices[k];
        if (hill.mTextureBlends[k] != sTerrainMaterial)
        {
            if (std::abs(hill.mTextureCoords[k].z - 7.0f) < 0.5f) waterfall++;
            continue;
        }
        // (a corner of the rock where the edge is, seen from above)
        const auto u = glm::dot(glm::vec2{p.x - a.x, p.z - a.z}, glm::vec2{-20, 20}) / 800.0f;
        const auto across = glm::length(glm::vec2{p.x, p.z} - glm::vec2{20 - 20 * u, -20 + 20 * u});
        if (u < 0.0f || u > 1.0f || across > 1e-3f) continue;
        onEdge++;
        EXPECT_NEAR(p.y, 20.0f * u, 1e-2f);
    }
    EXPECT_EQ(waterfall, 3u);
    EXPECT_GT(onEdge, 6u);
}

TEST(TerrainDetailTest, NoCracks)
{
    // Every edge of the finer hill is shared by two triangles, except at its
    // foot: the faces' cuts meet
    const auto hill = DetailHill(Pyramid(9.0f), 1.0f, {9.0f});
    std::map<std::pair<std::tuple<long, long, long>, std::tuple<long, long, long>>, int> edges{};
    const auto Key = [](glm::vec3 p){
        return std::tuple<long, long, long>{std::lround(p.x * 1000), std::lround(p.y * 1000), std::lround(p.z * 1000)}; };
    for (std::size_t t = 0; t + 2 < hill.mVertices.size(); t += 3)
    {
        if (hill.mTextureBlends[t] != sTerrainMaterial) continue;
        // (triangles without area, from cuts through a corner, do not count)
        const auto area = glm::length(glm::cross(
            hill.mVertices[t + 1] - hill.mVertices[t], hill.mVertices[t + 2] - hill.mVertices[t]));
        if (area < 1e-4f) continue;
        for (unsigned k = 0; k < 3; k++)
        {
            auto a = Key(hill.mVertices[t + k]);
            auto b = Key(hill.mVertices[t + (k + 1) % 3]);
            if (b < a) std::swap(a, b);
            edges[{a, b}]++;
        }
    }
    for (const auto& [edge, count] : edges)
    {
        const bool foot = std::get<1>(edge.first) == 0 && std::get<1>(edge.second) == 0;
        if (!foot)
        {
            EXPECT_EQ(count, 2);
        }
    }
}

TEST(TerrainDetailTest, FlatModelsStayAsTheyAre)
{
    auto mesh = Pyramid(9.0f);
    for (auto& p : mesh.mVertices) p.y = 0.0f;
    const auto result = DetailHill(mesh, 1.0f, {9.0f});
    EXPECT_EQ(result.mVertices.size(), mesh.mVertices.size());
}

}
}
