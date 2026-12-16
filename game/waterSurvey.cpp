#include "game/waterSurvey.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <set>
#include <unordered_map>

namespace Game {

namespace {

// How far beyond an edge to look (game units)
constexpr float sBeyond = 4.0f;
// Faces seen edge on from above (waterfalls) count when this close
constexpr float sEdgeOnReach = 20.0f;
constexpr float sCellSize = 800.0f;

int CellOf(float v) { return static_cast<int>(std::floor(v / sCellSize)); }
long long Key(int x, int y)
{
    return (static_cast<long long>(x) << 32) ^ static_cast<unsigned>(y);
}

WaterMap::Triangle Flat(const std::array<glm::vec3, 3>& t)
{
    return {glm::vec2{t[0]}, glm::vec2{t[1]}, glm::vec2{t[2]}};
}

float Area(const WaterMap::Triangle& t)
{
    return 0.5f * WaterMap::Cross(t[1] - t[0], t[2] - t[0]);
}

// Whether a point lies on a land face: inside it, or for a face seen edge
// on, near it
bool Covers(const WaterMap::Triangle& t, glm::vec2 p)
{
    if (std::abs(Area(t)) < 1.0f)
    {
        return std::min({
            WaterMap::SegmentDistance(t[0], t[1], p),
            WaterMap::SegmentDistance(t[1], t[2], p),
            WaterMap::SegmentDistance(t[2], t[0], p)}) <= sEdgeOnReach;
    }
    return WaterMap::DistanceTo(t, p) == 0.0f;
}

}

void WaterSurvey::AddWater(const std::string& model, const std::array<glm::vec3, 3>& triangle)
{
    if (std::abs(Area(Flat(triangle))) < 1.0f) return;
    mWater.emplace_back(Water{model, triangle});
}

void WaterSurvey::AddLand(const std::string& label, const Triangle& triangle)
{
    mLand.emplace_back(Land{label, triangle});
}

std::vector<WaterSurvey::Report> WaterSurvey::Run() const
{
    WaterMap water{};
    for (const auto& w : mWater) water.Add(Flat(w.mTriangle));

    // Land faces bucketed by cell
    std::unordered_map<long long, std::vector<unsigned>> cells{};
    for (unsigned i = 0; i < mLand.size(); i++)
    {
        const auto& t = mLand[i].mTriangle;
        const auto lo = glm::min(glm::min(t[0], t[1]), t[2]) - sEdgeOnReach;
        const auto hi = glm::max(glm::max(t[0], t[1]), t[2]) + sEdgeOnReach;
        for (auto cx = CellOf(lo.x); cx <= CellOf(hi.x); cx++)
            for (auto cy = CellOf(lo.y); cy <= CellOf(hi.y); cy++)
                cells[Key(cx, cy)].emplace_back(i);
    }
    const auto labelBeyond = [&](glm::vec2 p) -> std::string
    {
        std::set<std::string> labels{};
        const auto it = cells.find(Key(CellOf(p.x), CellOf(p.y)));
        if (it != cells.end())
            for (const auto i : it->second)
                if (Covers(mLand[i].mTriangle, p)) labels.emplace(mLand[i].mLabel);
        if (labels.empty()) return "nothing";
        if (labels.contains("bridge")) return "bridge";
        std::string joined{};
        for (const auto& label : labels)
            joined += (joined.empty() ? "" : "+") + label;
        return joined;
    };

    std::map<std::string, Report> reports{};
    std::vector<std::array<glm::vec2, 2>> shore{};
    for (const auto& w : mWater)
    {
        auto& report = reports[w.mModel];
        if (report.mTriangles == 0)
        {
            report.mModel = w.mModel;
            report.mMinHeight = std::numeric_limits<float>::max();
            report.mMaxHeight = std::numeric_limits<float>::lowest();
        }
        report.mTriangles++;
        const auto t = Flat(w.mTriangle);
        report.mArea += std::abs(Area(t));
        for (const auto& v : w.mTriangle)
        {
            report.mMinHeight = std::min(report.mMinHeight, v.z);
            report.mMaxHeight = std::max(report.mMaxHeight, v.z);
        }
        const auto centre = (t[0] + t[1] + t[2]) / 3.0f;
        for (unsigned k = 0; k < 3; k++)
        {
            const auto a = t[k];
            const auto b = t[(k + 1) % 3];
            const auto mid = 0.5f * (a + b);
            auto normal = glm::vec2{b.y - a.y, a.x - b.x};
            const auto length = glm::length(normal);
            if (length < 1e-3f) continue;
            normal /= length;
            if (glm::dot(normal, mid - centre) < 0.0f) normal = -normal;
            const auto beyond = mid + normal * sBeyond;
            if (water.Touches(beyond, 0.0f)) continue;
            shore.push_back({a, b});
            report.mShore[labelBeyond(beyond)]++;
        }
    }

    for (const auto& w : mWater)
    {
        const auto t = Flat(w.mTriangle);
        const auto centre = (t[0] + t[1] + t[2]) / 3.0f;
        auto distance = std::numeric_limits<float>::max();
        for (const auto& [a, b] : shore)
            distance = std::min(distance, WaterMap::SegmentDistance(a, b, centre));
        if (shore.empty()) distance = 0.0f;
        auto& report = reports[w.mModel];
        report.mMaxShoreDistance = std::max(report.mMaxShoreDistance, distance);
    }

    std::vector<Report> result{};
    for (auto& [_, report] : reports) result.emplace_back(std::move(report));
    return result;
}

}
