#include "graphics/terrainDetail.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <map>
#include <tuple>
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

// One place per 1/1000 of a model unit
Key ToKey(const glm::vec3& v)
{
    return Key{std::llround(v.x * 1000.0), std::llround(v.y * 1000.0), std::llround(v.z * 1000.0)};
}

// The edges of the kept faces (water, a waterfall) where they end: those
// only one of them has
std::vector<std::pair<glm::vec3, glm::vec3>> KeptRims(
    const MeshObject& mesh,
    const std::vector<bool>& terrain)
{
    struct EdgeHash
    {
        std::size_t operator()(const std::pair<Key, Key>& e) const
        {
            return KeyHash{}(e.first) * 31 ^ KeyHash{}(e.second);
        }
    };
    std::unordered_map<std::pair<Key, Key>, std::pair<unsigned, std::size_t>, EdgeHash> edges{};
    for (std::size_t t = 0; t + 2 < mesh.mVertices.size(); t += 3)
    {
        if (terrain[t / 3]) continue;
        for (unsigned k = 0; k < 3; k++)
        {
            auto a = ToKey(mesh.mVertices[t + k]);
            auto b = ToKey(mesh.mVertices[t + (k + 1) % 3]);
            if (a == b) continue;
            if (std::tie(b.x, b.y, b.z) < std::tie(a.x, a.y, a.z)) std::swap(a, b);
            auto& [count, first] = edges.try_emplace({a, b}, 0u, t + k).first->second;
            count++;
        }
    }
    std::vector<std::pair<glm::vec3, glm::vec3>> rims{};
    for (const auto& [edge, use] : edges)
    {
        if (use.first != 1) continue;
        const auto t = use.second / 3 * 3;
        const auto k = use.second - t;
        rims.emplace_back(mesh.mVertices[use.second], mesh.mVertices[t + (k + 1) % 3]);
    }
    return rims;
}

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
// (and from the water's edge: further, so the rock there bends gently)
constexpr float sWaterFreeCells = 5.0f;

// How far each corner of a hill may move (0 on its outline and where it
// meets the water, 1 a few cells away), and how near it is to the water's
// edge (1 on it, 0 from a few cells away)
struct Freedom
{
    std::vector<float> mAll;
    std::vector<float> mNearWater;
    std::vector<float> mRimDistance;
    // (0 on the outline and at the foot, 1 a few cells inside)
    std::vector<float> mInside;
};

Freedom RoundHill(
    MeshObject& mesh,
    const std::vector<bool>& terrain,
    float cell)
{
    std::vector<float> freedom(mesh.mVertices.size(), 1.0f);
    std::vector<float> nearWater(mesh.mVertices.size(), 0.0f);
    std::vector<float> rimDistance(mesh.mVertices.size(), std::numeric_limits<float>::max());
    std::vector<float> insideness(mesh.mVertices.size(), 0.0f);
    const auto rims = KeptRims(mesh, terrain);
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
    if (!(highest - lowest > 0.0f)) return {freedom, nearWater, rimDistance, insideness};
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
    // The kept faces (water, a waterfall) seen from above, their highest
    // point at each grid point: fixed at that height, so the rock rounded
    // around them goes down to the water and does not cover it
    std::vector<bool> outside(field.size());
    for (std::size_t g = 0; g < field.size(); g++) outside[g] = field[g] == sNone;
    std::vector<float> water(field.size(), sNone);
    for (std::size_t t = 0; t + 2 < mesh.mVertices.size(); t += 3)
    {
        if (terrain[t / 3]) continue;
        const glm::vec3 corner[3]{mesh.mVertices[t], mesh.mVertices[t + 1], mesh.mVertices[t + 2]};
        const glm::vec2 p[3]{
            {corner[0].x, corner[0].z}, {corner[1].x, corner[1].z}, {corner[2].x, corner[2].z}};
        const auto tlo = glm::min(glm::min(p[0], p[1]), p[2]);
        const auto thi = glm::max(glm::max(p[0], p[1]), p[2]);
        const auto x0 = static_cast<int>(std::floor((tlo.x - origin.x) / cell)) - 1;
        const auto x1 = static_cast<int>(std::ceil((thi.x - origin.x) / cell)) + 1;
        const auto z0 = static_cast<int>(std::floor((tlo.y - origin.y) / cell)) - 1;
        const auto z1 = static_cast<int>(std::ceil((thi.y - origin.y) / cell)) + 1;
        const auto Cross = [](glm::vec2 a, glm::vec2 b, glm::vec2 c){
            return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x); };
        const auto area = Cross(p[0], p[1], p[2]);
        for (int z = std::max(z0, 0); z <= std::min(z1, nz - 1); z++)
        {
            for (int x = std::max(x0, 0); x <= std::min(x1, nx - 1); x++)
            {
                const auto q = origin + glm::vec2{x, z} * cell;
                // On it seen from above: its height there. Within a cell of
                // its edges (a waterfall stands upright: it is only its
                // edges): the height of the edge's nearest point.
                auto height = sNone;
                if (std::abs(area) > 1e-9f)
                {
                    const auto w0 = Cross(p[1], p[2], q) / area;
                    const auto w1 = Cross(p[2], p[0], q) / area;
                    const auto w2 = Cross(p[0], p[1], q) / area;
                    if (w0 >= 0.0f && w1 >= 0.0f && w2 >= 0.0f)
                        height = w0 * corner[0].y + w1 * corner[1].y + w2 * corner[2].y;
                }
                for (unsigned e = 0; e < 3 && height == sNone; e++)
                {
                    const auto a = p[e];
                    const auto ab = p[(e + 1) % 3] - a;
                    const auto length = glm::dot(ab, ab);
                    const auto u = length > 0.0f
                        ? std::clamp(glm::dot(q - a, ab) / length, 0.0f, 1.0f) : 0.0f;
                    if (glm::length(a + u * ab - q) < cell)
                        height = glm::mix(corner[e].y, corner[(e + 1) % 3].y, u);
                }
                if (height == sNone) continue;
                auto& w = water[At(x, z)];
                w = std::max(w, height);
            }
        }
    }
    for (std::size_t g = 0; g < field.size(); g++)
        if (water[g] != sNone) field[g] = water[g];

    // Outside the hill: its edge carried outwards, fixed. A hill ends at
    // its foot, where that is the ground; but a range is made of several
    // models that meet at a high edge (a ridge cut through), which stays up.
    std::vector<bool> inside(field.size());
    for (std::size_t g = 0; g < field.size(); g++)
        inside[g] = field[g] != sNone && water[g] == sNone;
    {
        auto known = inside;
        for (std::size_t g = 0; g < field.size(); g++)
            if (water[g] != sNone) known[g] = true;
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

    // How far inside the hill's outline each grid point is, in cells
    // (chamfer distance, 0 outside it)
    std::vector<float> depth(field.size());
    for (std::size_t g = 0; g < field.size(); g++)
        depth[g] = outside[g] ? 0.0f : std::numeric_limits<float>::max();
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
        // Where it meets the water likewise, freed smoothly with the
        // distance (the rock beside a waterfall bends gently onto it)
        auto nearest = std::numeric_limits<float>::max();
        for (const auto& [a, b] : rims)
        {
            const auto ab = b - a;
            const auto u = std::clamp(glm::dot(v - a, ab) / glm::dot(ab, ab), 0.0f, 1.0f);
            nearest = std::min(nearest, glm::length(a + u * ab - v));
        }
        const auto w = std::clamp(nearest / (sWaterFreeCells * cell), 0.0f, 1.0f);
        const auto awayFromWater = w * w * (3.0f - 2.0f * w);
        freedom[i] = std::min(t * t * (3.0f - 2.0f * t), awayFromWater);
        nearWater[i] = 1.0f - awayFromWater;
        rimDistance[i] = nearest;
        insideness[i] = v.y <= footHeight ? 0.0f : t * t * (3.0f - 2.0f * t);
        if (v.y <= footHeight) continue;
        const auto rounded = lowest + (Sample(field, {v.x, v.z}) - lowest) * stretch;
        v.y = glm::mix(v.y, std::max(rounded, footHeight), freedom[i]);
    }
    return {freedom, nearWater, rimDistance, insideness};
}

// The rock near the water's edge, which the height field leaves as the
// original has it (a waterfall's cliffs stand upright, a height field cannot
// hold them), smoothed in space instead: each place towards the average of
// the places around it, the rim itself fixed. It does not follow the faces'
// connections, so the original's T joints make no creases.
void SmoothNearWater(
    MeshObject& mesh,
    const std::vector<bool>& terrain,
    const std::vector<unsigned>& place,
    const Freedom& freedom,
    float cell)
{
    const auto places = place.empty() ? 0u : *std::max_element(place.begin(), place.end()) + 1;
    std::vector<glm::vec3> position(places);
    std::vector<float> weight(places, 0.0f);
    // (only the rock's places: the water is no part of its shape)
    std::vector<bool> rock(places, false);
    for (std::size_t i = 0; i < mesh.mVertices.size(); i++)
    {
        position[place[i]] = mesh.mVertices[i];
        if (!terrain[i / 3]) continue;
        rock[place[i]] = true;
        // (none on the rim, fully from a cell away)
        const auto off = std::clamp(freedom.mRimDistance[i] / cell, 0.0f, 1.0f);
        // (and none on the hill's outline or at its foot, so it still meets
        // the ground and its neighbours)
        weight[place[i]] = std::max(weight[place[i]],
            freedom.mNearWater[i] * off * freedom.mInside[i]);
    }
    if (std::none_of(weight.begin(), weight.end(), [](float w){ return w > 0.0f; })) return;

    const auto radius = 2.5f * cell;
    const auto Bucket = [&](const glm::vec3& p){
        return Key{
            static_cast<long long>(std::floor(p.x / radius)),
            static_cast<long long>(std::floor(p.y / radius)),
            static_cast<long long>(std::floor(p.z / radius))};
    };
    for (unsigned round = 0; round < 8; round++)
    {
        std::unordered_map<Key, std::vector<unsigned>, KeyHash> buckets{};
        for (unsigned p = 0; p < places; p++)
            if (rock[p]) buckets[Bucket(position[p])].push_back(p);
        auto next = position;
        for (unsigned p = 0; p < places; p++)
        {
            if (weight[p] <= 0.0f) continue;
            const auto b = Bucket(position[p]);
            auto sum = glm::vec3{0.0f};
            float total = 0.0f;
            for (long long dx = -1; dx <= 1; dx++)
                for (long long dy = -1; dy <= 1; dy++)
                    for (long long dz = -1; dz <= 1; dz++)
                    {
                        const auto it = buckets.find(Key{b.x + dx, b.y + dy, b.z + dz});
                        if (it == buckets.end()) continue;
                        for (const auto q : it->second)
                        {
                            const auto d = glm::length(position[q] - position[p]) / radius;
                            if (d >= 1.0f) continue;
                            const auto w = (1.0f - d * d) * (1.0f - d * d);
                            sum += position[q] * w;
                            total += w;
                        }
                    }
            next[p] = glm::mix(position[p], sum / total, weight[p]);
        }
        position = std::move(next);
    }
    for (std::size_t i = 0; i < mesh.mVertices.size(); i++)
        if (terrain[i / 3]) mesh.mVertices[i] = position[place[i]];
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

MeshObject DetailHill(
    const MeshObject& mesh,
    float scale,
    const std::vector<float>& keptLayers)
{
    const auto Kept = [&](const MeshObject& m, std::size_t i){
        return m.mTextureBlends[i] > 0.0f
            && std::any_of(keptLayers.begin(), keptLayers.end(), [&](float layer){
                return std::abs(m.mTextureCoords[i].z - layer) < 0.5f; });
    };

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
        [&](const std::array<unsigned, 3>& corner){ return !Kept(mesh, corner[0]); },
        cell / scale);

    const auto triangles = split.mVertices.size() / 3;
    std::vector<bool> terrain(triangles);
    for (std::size_t t = 0; t < triangles; t++)
        terrain[t] = !Kept(split, t * 3);

    // Corners at one place are one vertex (the triangles come apart)
    std::unordered_map<Key, unsigned, KeyHash> places{};
    std::vector<unsigned> place(split.mVertices.size());
    for (std::size_t i = 0; i < split.mVertices.size(); i++)
    {
        const auto& v = split.mVertices[i];
        place[i] = places.try_emplace(ToKey(v), static_cast<unsigned>(places.size())).first->second;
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

    const auto rounded = RoundHill(split, terrain, cell / scale);
    const auto& freedom = rounded.mAll;
    SmoothNearWater(split, terrain, place, rounded, cell / scale);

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
