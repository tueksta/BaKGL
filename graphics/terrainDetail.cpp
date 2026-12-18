#include "graphics/terrainDetail.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <map>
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

// Normals smooth over the hill seen from above: the faces' normals (by area,
// the way each face's own normal points) gathered on a square grid and read
// back where each corner stands. Neighbouring faces that do not share their
// corners (T joints in the original) still get the same light.
std::vector<glm::vec3> GridNormals(
    const MeshObject& mesh,
    const std::vector<bool>& terrain,
    float cell)
{
    auto lo = glm::vec2{std::numeric_limits<float>::max()};
    auto hi = glm::vec2{std::numeric_limits<float>::lowest()};
    for (std::size_t i = 0; i < mesh.mVertices.size(); i++)
    {
        if (!terrain[i / 3]) continue;
        lo = glm::min(lo, glm::vec2{mesh.mVertices[i].x, mesh.mVertices[i].z});
        hi = glm::max(hi, glm::vec2{mesh.mVertices[i].x, mesh.mVertices[i].z});
    }
    std::vector<glm::vec3> result(mesh.mVertices.size(), glm::vec3{0, 1, 0});
    if (lo.x > hi.x) return result;
    const auto nx = static_cast<int>(std::ceil((hi.x - lo.x) / cell)) + 2;
    const auto nz = static_cast<int>(std::ceil((hi.y - lo.y) / cell)) + 2;
    const auto At = [&](int x, int z){ return static_cast<std::size_t>(z) * nx + x; };
    std::vector<glm::vec3> grid(static_cast<std::size_t>(nx) * nz, glm::vec3{0.0f});
    const auto Corners = [&](glm::vec2 p, auto&& visit){
        const auto q = (p - lo) / cell;
        const auto x = std::clamp(static_cast<int>(std::floor(q.x)), 0, nx - 2);
        const auto z = std::clamp(static_cast<int>(std::floor(q.y)), 0, nz - 2);
        const auto f = glm::clamp(q - glm::vec2{x, z}, glm::vec2{0.0f}, glm::vec2{1.0f});
        visit(At(x, z), (1 - f.x) * (1 - f.y));
        visit(At(x + 1, z), f.x * (1 - f.y));
        visit(At(x, z + 1), (1 - f.x) * f.y);
        visit(At(x + 1, z + 1), f.x * f.y);
    };
    for (std::size_t t = 0; t + 2 < mesh.mVertices.size(); t += 3)
    {
        if (!terrain[t / 3]) continue;
        const auto& a = mesh.mVertices[t];
        auto n = glm::cross(mesh.mVertices[t + 1] - a, mesh.mVertices[t + 2] - a);
        if (glm::dot(n, mesh.mNormals[t]) < 0.0f) n = -n;
        // At each corner, so a large face spreads its light over the grid
        for (unsigned k = 0; k < 3; k++)
        {
            const auto& v = mesh.mVertices[t + k];
            Corners({v.x, v.z}, [&](std::size_t g, float w){ grid[g] += n * w; });
        }
    }
    for (std::size_t i = 0; i < mesh.mVertices.size(); i++)
    {
        if (!terrain[i / 3]) continue;
        auto sum = glm::vec3{0.0f};
        const auto& v = mesh.mVertices[i];
        Corners({v.x, v.z}, [&](std::size_t g, float w){ sum += grid[g] * w; });
        if (glm::length(sum) > 0.0f) result[i] = glm::normalize(sum);
    }
    return result;
}

// Returns for each corner how far it may move: 0 on the hill's outline,
// 1 a few cells inside it
// (how many grid cells from the outline a hill's corners are fully rounded)
constexpr float sFreeCells = 3.0f;

std::vector<float> RoundHill(
    MeshObject& mesh,
    const std::vector<bool>& terrain,
    float cell)
{
    std::vector<float> freedom(mesh.mVertices.size(), 1.0f);
    // The hill as a height field on a square grid: the highest point of its
    // faces above each grid point (a hill has nothing below its slopes).
    // Blurring that instead of the mesh does not depend on how its faces
    // join: the original's faces meet with T joints in places, and a mesh
    // blur kept creases there.
    auto lo = glm::vec2{std::numeric_limits<float>::max()};
    auto hi = glm::vec2{std::numeric_limits<float>::lowest()};
    float lowest = std::numeric_limits<float>::max();
    float highest = std::numeric_limits<float>::lowest();
    for (std::size_t i = 0; i < mesh.mVertices.size(); i++)
    {
        if (!terrain[i / 3]) continue;
        const auto& v = mesh.mVertices[i];
        lo = glm::min(lo, glm::vec2{v.x, v.z});
        hi = glm::max(hi, glm::vec2{v.x, v.z});
        lowest = std::min(lowest, v.y);
        highest = std::max(highest, v.y);
    }
    if (!(highest - lowest > 0.0f)) return freedom;
    const auto nx = static_cast<int>(std::ceil((hi.x - lo.x) / cell)) + 3;
    const auto nz = static_cast<int>(std::ceil((hi.y - lo.y) / cell)) + 3;
    const auto origin = lo - glm::vec2{cell};
    const auto At = [&](int x, int z){ return static_cast<std::size_t>(z) * nx + x; };
    constexpr float sNone = std::numeric_limits<float>::lowest();
    std::vector<float> field(static_cast<std::size_t>(nx) * nz, sNone);
    for (std::size_t t = 0; t + 2 < mesh.mVertices.size(); t += 3)
    {
        if (!terrain[t / 3]) continue;
        const auto& a = mesh.mVertices[t];
        const auto& b = mesh.mVertices[t + 1];
        const auto& c = mesh.mVertices[t + 2];
        const auto e1 = glm::vec2{b.x - a.x, b.z - a.z};
        const auto e2 = glm::vec2{c.x - a.x, c.z - a.z};
        const auto det = e1.x * e2.y - e1.y * e2.x;
        if (std::abs(det) < 1e-9f) continue;
        const auto tlo = glm::min(glm::min(glm::vec2{a.x, a.z}, glm::vec2{b.x, b.z}), glm::vec2{c.x, c.z});
        const auto thi = glm::max(glm::max(glm::vec2{a.x, a.z}, glm::vec2{b.x, b.z}), glm::vec2{c.x, c.z});
        const auto x0 = static_cast<int>(std::floor((tlo.x - origin.x) / cell));
        const auto x1 = static_cast<int>(std::ceil((thi.x - origin.x) / cell));
        const auto z0 = static_cast<int>(std::floor((tlo.y - origin.y) / cell));
        const auto z1 = static_cast<int>(std::ceil((thi.y - origin.y) / cell));
        for (int z = std::max(z0, 0); z <= std::min(z1, nz - 1); z++)
        {
            for (int x = std::max(x0, 0); x <= std::min(x1, nx - 1); x++)
            {
                const auto p = origin + glm::vec2{x, z} * cell - glm::vec2{a.x, a.z};
                const auto u = (p.x * e2.y - p.y * e2.x) / det;
                const auto v = (e1.x * p.y - e1.y * p.x) / det;
                constexpr float sEdge = -1e-4f;
                if (u < sEdge || v < sEdge || u + v > 1.0f - sEdge) continue;
                const auto y = a.y + u * (b.y - a.y) + v * (c.y - a.y);
                field[At(x, z)] = std::max(field[At(x, z)], y);
            }
        }
    }
    // Outside the hill: its edge carried outwards, fixed. A hill ends at
    // its foot, where that is the ground; but a range is made of several
    // models that meet at a high edge (a ridge cut through), which stays up.
    std::vector<bool> inside(field.size());
    for (std::size_t g = 0; g < field.size(); g++) inside[g] = field[g] != sNone;
    {
        auto known = inside;
        while (true)
        {
            auto grown = known;
            for (int z = 0; z < nz; z++)
            {
                for (int x = 0; x < nx; x++)
                {
                    const auto g = At(x, z);
                    if (known[g]) continue;
                    float sum = 0.0f;
                    int count = 0;
                    for (const auto& [dx, dz] : {std::pair{-1, 0}, {1, 0}, {0, -1}, {0, 1}})
                    {
                        const auto ox = x + dx;
                        const auto oz = z + dz;
                        if (ox < 0 || oz < 0 || ox >= nx || oz >= nz || !known[At(ox, oz)]) continue;
                        sum += field[At(ox, oz)];
                        count++;
                    }
                    if (count == 0) continue;
                    field[g] = sum / count;
                    grown[g] = true;
                }
            }
            if (grown == known) break;
            known = std::move(grown);
        }
        for (std::size_t g = 0; g < field.size(); g++)
            if (!known[g]) field[g] = lowest;
    }

    // How far inside the hill each grid point is, in cells (chamfer
    // distance, 0 outside)
    std::vector<float> depth(field.size());
    for (std::size_t g = 0; g < field.size(); g++)
        depth[g] = inside[g] ? std::numeric_limits<float>::max() : 0.0f;
    const auto Relax = [&](int x, int z, int dx, int dz, float d){
        const auto ox = x + dx;
        const auto oz = z + dz;
        if (ox < 0 || oz < 0 || ox >= nx || oz >= nz) return;
        depth[At(x, z)] = std::min(depth[At(x, z)], depth[At(ox, oz)] + d);
    };
    constexpr float sDiagonal = 1.41421356f;
    for (int z = 0; z < nz; z++)
        for (int x = 0; x < nx; x++)
        {
            Relax(x, z, -1, 0, 1.0f); Relax(x, z, 0, -1, 1.0f);
            Relax(x, z, -1, -1, sDiagonal); Relax(x, z, 1, -1, sDiagonal);
        }
    for (int z = nz - 1; z >= 0; z--)
        for (int x = nx - 1; x >= 0; x--)
        {
            Relax(x, z, 1, 0, 1.0f); Relax(x, z, 0, 1, 1.0f);
            Relax(x, z, 1, 1, sDiagonal); Relax(x, z, -1, 1, sDiagonal);
        }

    // Blurred over about a quarter of the hill: ridges and peaks rounded.
    // Taubin's two steps, so it does not sink in.
    const auto radius = std::max(hi.x - lo.x, hi.y - lo.y) / 4.0f;
    const auto steps = std::clamp(static_cast<int>(std::pow(radius / cell, 2.0f)), 4, 400);
    std::vector<float> next(field.size());
    for (int step = 0; step < 2 * steps; step++)
    {
        const float factor = (step % 2 == 0) ? 0.5f : -0.53f;
        for (int z = 0; z < nz; z++)
        {
            for (int x = 0; x < nx; x++)
            {
                const auto g = At(x, z);
                if (!inside[g] || x == 0 || z == 0 || x == nx - 1 || z == nz - 1)
                {
                    next[g] = field[g];
                    continue;
                }
                const auto average = 0.25f * (field[At(x - 1, z)] + field[At(x + 1, z)]
                    + field[At(x, z - 1)] + field[At(x, z + 1)]);
                next[g] = field[g] + factor * (average - field[g]);
            }
        }
        std::swap(field, next);
    }
    float newHighest = lowest;
    for (std::size_t g = 0; g < field.size(); g++)
        if (inside[g]) newHighest = std::max(newHighest, field[g]);
    const auto stretch = newHighest > lowest ? (highest - lowest) / (newHighest - lowest) : 1.0f;

    // Each point of the hill from the blurred field where it stands (the
    // same height wherever it is shared); the foot stays
    const auto footHeight = lowest + 0.02f * (highest - lowest);
    const auto Sample = [&](const std::vector<float>& values, glm::vec2 p){
        const auto q = (p - origin) / cell;
        const auto x = std::clamp(static_cast<int>(std::floor(q.x)), 0, nx - 2);
        const auto z = std::clamp(static_cast<int>(std::floor(q.y)), 0, nz - 2);
        const auto f = glm::clamp(q - glm::vec2{x, z}, glm::vec2{0.0f}, glm::vec2{1.0f});
        const auto top = values[At(x, z)] + f.x * (values[At(x + 1, z)] - values[At(x, z)]);
        const auto bottom = values[At(x, z + 1)] + f.x * (values[At(x + 1, z + 1)] - values[At(x, z + 1)]);
        return top + f.y * (bottom - top);
    };
    for (std::size_t i = 0; i < mesh.mVertices.size(); i++)
    {
        if (!terrain[i / 3]) continue;
        auto& v = mesh.mVertices[i];
        // On the outline it stays where the original has it, so the
        // neighbouring model still meets it; free a few cells inside
        const auto t = std::clamp((Sample(depth, {v.x, v.z}) - 1.0f) / sFreeCells, 0.0f, 1.0f);
        freedom[i] = t * t * (3.0f - 2.0f * t);
        if (v.y <= footHeight) continue;
        const auto rounded = lowest + (Sample(field, {v.x, v.z}) - lowest) * stretch;
        v.y = glm::mix(v.y, std::max(rounded, footHeight), freedom[i]);
    }
    return freedom;
}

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

    const auto freedom = RoundHill(split, terrain, cell / scale);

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
            auto d = HillNoise(metres / 18.0f) + 0.15f * HillNoise(metres / 5.0f + 7.0f);
            if (d > 0.0f) d *= 0.4f;
            split.mVertices[i] += n * (d * amplitude * foot * foot * (3.0f - 2.0f * foot)
                * freedom[i] / scale);
        }
        Smooth(normals, nullptr);
    }

    const auto smoothNormals = GridNormals(split, terrain, cell / scale);
    for (std::size_t i = 0; i < split.mVertices.size(); i++)
    {
        if (!terrain[i / 3]) continue;
        const auto p = place[i];
        split.mNormals[i] = smoothNormals[i];
        if (tint.a > 0.0f) split.mColors[i] = tint / tint.a * split.mColors[i].a;
        const auto metres = split.mVertices[i] * scale;
        split.mTextureCoords[i] = glm::vec3{metres.x, metres.z, -1.0f - metres.y};
        split.mTextureBlends[i] = sTerrainMaterial;
    }
    return split;
}

}
