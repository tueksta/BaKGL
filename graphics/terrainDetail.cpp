#include "graphics/terrainDetail.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <unordered_map>

namespace Graphics {

namespace {

float Hash(int x, int y, int z)
{
    std::uint32_t h = static_cast<std::uint32_t>(x) * 374761393u
        + static_cast<std::uint32_t>(y) * 668265263u
        + static_cast<std::uint32_t>(z) * 2147483647u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return static_cast<float>(h) / 4294967295.0f;
}

float ValueNoise(glm::vec3 p)
{
    const auto i = glm::floor(p);
    auto f = p - i;
    f = f * f * (3.0f - 2.0f * f);
    const int x = static_cast<int>(i.x), y = static_cast<int>(i.y), z = static_cast<int>(i.z);
    const auto Lerp = [](float a, float b, float t){ return a + (b - a) * t; };
    return Lerp(
        Lerp(Lerp(Hash(x, y, z), Hash(x + 1, y, z), f.x),
             Lerp(Hash(x, y + 1, z), Hash(x + 1, y + 1, z), f.x), f.y),
        Lerp(Lerp(Hash(x, y, z + 1), Hash(x + 1, y, z + 1), f.x),
             Lerp(Hash(x, y + 1, z + 1), Hash(x + 1, y + 1, z + 1), f.x), f.y),
        f.z);
}

struct Key
{
    long long x, y, z;
    bool operator==(const Key&) const = default;
};

struct KeyHash
{
    std::size_t operator()(const Key& k) const
    {
        return std::hash<long long>{}(k.x * 73856093LL ^ k.y * 19349663LL ^ k.z * 83492791LL);
    }
};

}

float HillNoise(glm::vec3 p)
{
    float sum = 0.0f;
    float amplitude = 0.5f;
    float total = 0.0f;
    for (unsigned octave = 0; octave < 4; octave++)
    {
        sum += amplitude * ValueNoise(p);
        total += amplitude;
        p = p * 2.03f + glm::vec3{17.1f, 3.7f, 29.3f};
        amplitude *= 0.5f;
    }
    return sum / total * 2.0f - 1.0f;
}

MeshObject DetailHill(const MeshObject& mesh, float scale, float waterLayer)
{
    const auto IsWater = [&](unsigned i){
        return std::abs(mesh.mTextureCoords[i].z - waterLayer) < 0.5f; };

    // The cells: a few metres, more for the large backdrop models
    auto lo = glm::vec3{std::numeric_limits<float>::max()};
    auto hi = glm::vec3{std::numeric_limits<float>::lowest()};
    for (const auto& v : mesh.mVertices)
    {
        lo = glm::min(lo, v);
        hi = glm::max(hi, v);
    }
    if (mesh.mVertices.empty()) return mesh;
    // (flat ones, such as a backdrop lying on the ground, stay as they are)
    if ((hi.y - lo.y) * scale < 1.0f) return mesh;
    const auto size = glm::max(hi.x - lo.x, hi.z - lo.z) * scale;
    const auto cell = std::clamp(size / 40.0f, 3.0f, 12.0f);

    auto split = SplitOnGrid(
        mesh,
        [&](const std::array<unsigned, 3>& corner){ return !IsWater(corner[0]); },
        cell / scale);

    const auto triangles = split.mVertices.size() / 3;
    std::vector<bool> terrain(triangles);
    for (std::size_t t = 0; t < triangles; t++)
        terrain[t] = std::abs(split.mTextureCoords[t * 3].z - waterLayer) >= 0.5f;

    // Corners at one place are one vertex (the triangles come apart)
    std::unordered_map<Key, unsigned, KeyHash> places{};
    std::vector<unsigned> place(split.mVertices.size());
    for (std::size_t i = 0; i < split.mVertices.size(); i++)
    {
        const auto& v = split.mVertices[i];
        const Key key{
            std::llround(v.x * 1000.0), std::llround(v.y * 1000.0), std::llround(v.z * 1000.0)};
        place[i] = places.try_emplace(key, static_cast<unsigned>(places.size())).first->second;
    }

    // Normals and colours of each place: the faces around it, by area
    const auto Smooth = [&](std::vector<glm::vec3>& normals, std::vector<glm::vec4>* colors)
    {
        normals.assign(places.size(), glm::vec3{0.0f});
        if (colors) colors->assign(places.size(), glm::vec4{0.0f});
        for (std::size_t t = 0; t < triangles; t++)
        {
            if (!terrain[t]) continue;
            const auto i = t * 3;
            const auto& a = split.mVertices[i];
            auto n = glm::cross(split.mVertices[i + 1] - a, split.mVertices[i + 2] - a);
            // The way the face's own normal points
            if (glm::dot(n, split.mNormals[i]) < 0.0f) n = -n;
            const auto area = glm::length(n);
            for (unsigned k = 0; k < 3; k++)
            {
                normals[place[i + k]] += n;
                if (colors) (*colors)[place[i + k]] += split.mColors[i + k] * area;
            }
        }
    };

    std::vector<glm::vec3> normals{};
    std::vector<glm::vec4> colors{};
    Smooth(normals, &colors);
    // One colour for the whole hill (its faces' colours by area): the
    // original shades its faces with their colours, the light does that now
    auto tint = glm::vec4{0.0f};
    for (const auto& c : colors) tint += c;

    // Raised and lowered along the smooth normal, nothing at the foot,
    // lowered more than raised (stays inside its outline on the map)
    const auto height = (hi.y - lo.y) * scale;
    const auto amplitude = std::min(0.1f * height, 8.0f);
    if (amplitude > 0.2f)
    {
        for (std::size_t i = 0; i < split.mVertices.size(); i++)
        {
            if (!terrain[i / 3]) continue;
            const auto p = place[i];
            const auto n = glm::length(normals[p]) > 0.0f
                ? glm::normalize(normals[p]) : glm::vec3{0, 1, 0};
            const auto metres = split.mVertices[i] * scale;
            const auto above = metres.y - lo.y * scale;
            const auto foot = std::clamp(above / (0.25f * height), 0.0f, 1.0f);
            auto d = HillNoise(metres / 18.0f) + 0.35f * HillNoise(metres / 5.0f + 7.0f);
            if (d > 0.0f) d *= 0.4f;
            split.mVertices[i] += n * (d * amplitude * foot * foot * (3.0f - 2.0f * foot) / scale);
        }
        Smooth(normals, nullptr);
    }

    for (std::size_t i = 0; i < split.mVertices.size(); i++)
    {
        if (!terrain[i / 3]) continue;
        const auto p = place[i];
        if (glm::length(normals[p]) > 0.0f) split.mNormals[i] = glm::normalize(normals[p]);
        if (tint.a > 0.0f) split.mColors[i] = tint / tint.a * split.mColors[i].a;
        const auto metres = split.mVertices[i] * scale;
        split.mTextureCoords[i] = glm::vec3{metres.x, metres.z, -1.0f - metres.y};
        split.mTextureBlends[i] = sTerrainMaterial;
    }
    return split;
}

}
