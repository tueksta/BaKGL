#pragma once

#include <glm/glm.hpp>

#include <array>
#include <cmath>
#include <optional>
#include <unordered_map>
#include <vector>

namespace Game {

// Square cells for bucketing shapes on the map (game units)
struct MapCells
{
    static constexpr float sCellSize = 3200.0f;

    static int CellOf(float v) { return static_cast<int>(std::floor(v / sCellSize)); }
    static long long Key(int x, int y)
    {
        return (static_cast<long long>(x) << 32) ^ static_cast<unsigned>(y);
    }
};

// Where water is drawn, seen from above (game units): the triangles of the
// zone's faces with the river texture. The original's collision outlines
// only cover the river channels, in pieces with gaps between them, and
// none of the wide water at a river mouth; this blocks wherever water is
// drawn. Bucketed in square cells for fast lookups.
class WaterMap
{
public:
    using Triangle = std::array<glm::vec2, 3>;

    void Clear()
    {
        mTriangles.clear();
        mHeights.clear();
        mCells.clear();
    }

    // (height: of the water surface, game units)
    void Add(const Triangle& t, float height = 0.0f)
    {
        // Flat on the map (a face seen edge on from above): nothing to stand on
        const auto area = Cross(t[1] - t[0], t[2] - t[0]);
        if (std::abs(area) < 1.0f) return;
        const auto index = static_cast<unsigned>(mTriangles.size());
        mTriangles.emplace_back(t);
        mHeights.emplace_back(height);
        const auto lo = glm::min(glm::min(t[0], t[1]), t[2]);
        const auto hi = glm::max(glm::max(t[0], t[1]), t[2]);
        for (auto cx = CellOf(lo.x); cx <= CellOf(hi.x); cx++)
            for (auto cy = CellOf(lo.y); cy <= CellOf(hi.y); cy++)
                mCells[Key(cx, cy)].emplace_back(index);
    }

    bool Empty() const { return mTriangles.empty(); }

    // The height of the water at a point, if there is water
    std::optional<float> HeightAt(glm::vec2 point) const
    {
        const auto it = mCells.find(Key(CellOf(point.x), CellOf(point.y)));
        if (it == mCells.end()) return std::nullopt;
        for (const auto index : it->second)
            if (DistanceTo(mTriangles[index], point) == 0.0f) return mHeights[index];
        return std::nullopt;
    }

    // Whether a circle (centre, radius) touches water
    bool Touches(glm::vec2 centre, float radius) const
    {
        for (auto cx = CellOf(centre.x - radius); cx <= CellOf(centre.x + radius); cx++)
        {
            for (auto cy = CellOf(centre.y - radius); cy <= CellOf(centre.y + radius); cy++)
            {
                const auto it = mCells.find(Key(cx, cy));
                if (it == mCells.end()) continue;
                for (const auto index : it->second)
                {
                    if (DistanceTo(mTriangles[index], centre) <= radius) return true;
                }
            }
        }
        return false;
    }

    // Distance from a point to a triangle (0 inside)
    static float DistanceTo(const Triangle& t, glm::vec2 p)
    {
        const auto d0 = Cross(t[1] - t[0], p - t[0]);
        const auto d1 = Cross(t[2] - t[1], p - t[1]);
        const auto d2 = Cross(t[0] - t[2], p - t[2]);
        const bool hasNeg = d0 < 0 || d1 < 0 || d2 < 0;
        const bool hasPos = d0 > 0 || d1 > 0 || d2 > 0;
        if (!(hasNeg && hasPos)) return 0.0f;
        return std::min({
            SegmentDistance(t[0], t[1], p),
            SegmentDistance(t[1], t[2], p),
            SegmentDistance(t[2], t[0], p)});
    }

    static float Cross(glm::vec2 a, glm::vec2 b) { return a.x * b.y - a.y * b.x; }
    static float SegmentDistance(glm::vec2 a, glm::vec2 b, glm::vec2 p)
    {
        const auto ab = b - a;
        const auto t = glm::clamp(glm::dot(p - a, ab) / glm::max(glm::dot(ab, ab), 1e-6f), 0.0f, 1.0f);
        return glm::length(p - (a + t * ab));
    }

private:
    using Cells = MapCells;
    static int CellOf(float v) { return Cells::CellOf(v); }
    static long long Key(int x, int y) { return Cells::Key(x, y); }

    std::vector<Triangle> mTriangles;
    std::vector<float> mHeights;
    std::unordered_map<long long, std::vector<unsigned>> mCells;
};

// Walls seen from above (game units): line segments the body may not
// touch. The bridges' sides: their walkable areas end inside the stone
// walls, and nothing in the original data blocks the walls themselves.
class WallMap
{
public:
    using Segment = std::array<glm::vec2, 2>;

    void Clear()
    {
        mSegments.clear();
        mCells.clear();
    }

    void Add(const Segment& s)
    {
        const auto index = static_cast<unsigned>(mSegments.size());
        mSegments.emplace_back(s);
        const auto lo = glm::min(s[0], s[1]);
        const auto hi = glm::max(s[0], s[1]);
        for (auto cx = MapCells::CellOf(lo.x); cx <= MapCells::CellOf(hi.x); cx++)
            for (auto cy = MapCells::CellOf(lo.y); cy <= MapCells::CellOf(hi.y); cy++)
                mCells[MapCells::Key(cx, cy)].emplace_back(index);
    }

    // The part of an edge (x, y, height) above a height, if any
    static std::optional<Segment> PartAbove(glm::vec3 a, glm::vec3 b, float height)
    {
        if (a.z < b.z) std::swap(a, b);
        if (a.z <= height) return std::nullopt;
        if (b.z >= height) return Segment{glm::vec2{a}, glm::vec2{b}};
        const auto t = (a.z - height) / (a.z - b.z);
        return Segment{glm::vec2{a}, glm::vec2{a} + t * (glm::vec2{b} - glm::vec2{a})};
    }

    // Whether a circle (centre, radius) touches a wall
    bool Touches(glm::vec2 centre, float radius) const
    {
        return Distance(centre, centre, radius) <= radius;
    }

    // Whether a circle moving from one point to another touches a wall on
    // the way (a step can be longer than the body is wide: checking only
    // where it ends let the party step over a wall's thin outline)
    bool Touches(glm::vec2 from, glm::vec2 to, float radius) const
    {
        return Distance(from, to, radius) <= radius;
    }

    // Whether a step brings the body (radius) into a wall, or nearer to one
    // it touches already (so it can always step away or along, never in)
    bool Blocks(glm::vec2 from, glm::vec2 to, float radius) const
    {
        const auto onTheWay = Distance(from, to, radius);
        if (onTheWay > radius) return false;
        constexpr float sTolerance = 1.0f;
        return onTheWay < Distance(from, from, radius) - sTolerance;
    }

    // The nearest a point moving from one point to another comes to a wall,
    // if within reach (else more than reach)
    float Distance(glm::vec2 from, glm::vec2 to, float reach) const
    {
        float best = reach + 1.0f;
        const auto lo = glm::min(from, to) - reach;
        const auto hi = glm::max(from, to) + reach;
        for (auto cx = MapCells::CellOf(lo.x); cx <= MapCells::CellOf(hi.x); cx++)
        {
            for (auto cy = MapCells::CellOf(lo.y); cy <= MapCells::CellOf(hi.y); cy++)
            {
                const auto it = mCells.find(MapCells::Key(cx, cy));
                if (it == mCells.end()) continue;
                for (const auto index : it->second)
                {
                    const auto& s = mSegments[index];
                    best = std::min(best, SegmentsDistance(s[0], s[1], from, to));
                }
            }
        }
        return best;
    }

    // Distance between two segments (0 where they cross)
    static float SegmentsDistance(glm::vec2 a, glm::vec2 b, glm::vec2 c, glm::vec2 d)
    {
        const auto Side = [](glm::vec2 p, glm::vec2 q, glm::vec2 r)
        {
            return WaterMap::Cross(q - p, r - p);
        };
        const auto d1 = Side(c, d, a);
        const auto d2 = Side(c, d, b);
        const auto d3 = Side(a, b, c);
        const auto d4 = Side(a, b, d);
        if (((d1 > 0 && d2 < 0) || (d1 < 0 && d2 > 0))
            && ((d3 > 0 && d4 < 0) || (d3 < 0 && d4 > 0)))
        {
            return 0.0f;
        }
        return std::min({
            WaterMap::SegmentDistance(a, b, c),
            WaterMap::SegmentDistance(a, b, d),
            WaterMap::SegmentDistance(c, d, a),
            WaterMap::SegmentDistance(c, d, b)});
    }

private:
    std::vector<Segment> mSegments;
    std::unordered_map<long long, std::vector<unsigned>> mCells;
};

}
