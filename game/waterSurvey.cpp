#include "game/waterSurvey.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <queue>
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

// The land faces, bucketed by cell, and what lies at a point: "bridge"
// wins, otherwise the labels found joined with '+', or "nothing"
class LandIndex
{
public:
    explicit LandIndex(const std::vector<WaterSurvey::Land>& land)
    :
        mLand{land}
    {
        for (unsigned i = 0; i < mLand.size(); i++)
        {
            const auto& t = mLand[i].mTriangle;
            const auto lo = glm::min(glm::min(t[0], t[1]), t[2]) - sEdgeOnReach;
            const auto hi = glm::max(glm::max(t[0], t[1]), t[2]) + sEdgeOnReach;
            for (auto cx = CellOf(lo.x); cx <= CellOf(hi.x); cx++)
                for (auto cy = CellOf(lo.y); cy <= CellOf(hi.y); cy++)
                    mCells[Key(cx, cy)].emplace_back(i);
        }
    }

    std::string LabelAt(glm::vec2 p) const
    {
        std::set<std::string> labels{};
        const auto it = mCells.find(Key(CellOf(p.x), CellOf(p.y)));
        if (it != mCells.end())
            for (const auto i : it->second)
                if (Covers(mLand[i].mTriangle, p)) labels.emplace(mLand[i].mLabel);
        if (labels.empty()) return "nothing";
        if (labels.contains("bridge")) return "bridge";
        std::string joined{};
        for (const auto& label : labels)
            joined += (joined.empty() ? "" : "+") + label;
        return joined;
    }

    // Whether a land face with this label lies within reach of a point
    bool Near(glm::vec2 p, const std::string& label, float reach) const
    {
        for (auto cx = CellOf(p.x - reach); cx <= CellOf(p.x + reach); cx++)
        {
            for (auto cy = CellOf(p.y - reach); cy <= CellOf(p.y + reach); cy++)
            {
                const auto it = mCells.find(Key(cx, cy));
                if (it == mCells.end()) continue;
                for (const auto i : it->second)
                {
                    const auto& t = mLand[i].mTriangle;
                    if (mLand[i].mLabel != label) continue;
                    const auto distance = std::min({
                        WaterMap::SegmentDistance(t[0], t[1], p),
                        WaterMap::SegmentDistance(t[1], t[2], p),
                        WaterMap::SegmentDistance(t[2], t[0], p),
                        WaterMap::DistanceTo(t, p)});
                    if (distance <= reach) return true;
                }
            }
        }
        return false;
    }

    // Whether land other than a bridge stands out of water at this height
    bool RaisedAt(glm::vec2 p, float waterHeight) const
    {
        const auto it = mCells.find(Key(CellOf(p.x), CellOf(p.y)));
        if (it == mCells.end()) return false;
        return std::any_of(it->second.begin(), it->second.end(), [&](unsigned i){
            const auto& land = mLand[i];
            return land.mLabel != "bridge"
                && land.mTop > waterHeight + WaterSurvey::sRaised
                && Covers(land.mTriangle, p); });
    }

private:
    const std::vector<WaterSurvey::Land>& mLand;
    std::unordered_map<long long, std::vector<unsigned>> mCells{};
};

}

void WaterSurvey::AddWater(const std::string& model, const std::array<glm::vec3, 3>& triangle)
{
    if (std::abs(Area(Flat(triangle))) < 1.0f) return;
    mWater.emplace_back(Water{model, triangle});
}

void WaterSurvey::AddLand(const std::string& label, const std::array<glm::vec3, 3>& triangle)
{
    mLand.emplace_back(Land{
        label,
        Flat(triangle),
        std::max({triangle[0].z, triangle[1].z, triangle[2].z})});
}

std::optional<std::array<std::uint8_t, 4>> WaterSurvey::Field::At(glm::vec2 point) const
{
    const auto cell = glm::floor((point - mOrigin) / mCellSize);
    if (cell.x < 0 || cell.y < 0 || cell.x >= mWidth || cell.y >= mHeight) return std::nullopt;
    const auto i = (static_cast<std::size_t>(cell.y) * mWidth + static_cast<std::size_t>(cell.x)) * 4;
    return std::array<std::uint8_t, 4>{mTexels[i], mTexels[i + 1], mTexels[i + 2], mTexels[i + 3]};
}

std::optional<std::uint8_t> WaterSurvey::Field::FoamAt(glm::vec2 point) const
{
    const auto cell = glm::floor((point - mOrigin) / mCellSize);
    if (cell.x < 0 || cell.y < 0 || cell.x >= mWidth || cell.y >= mHeight) return std::nullopt;
    return mFoam[static_cast<std::size_t>(cell.y) * mWidth + static_cast<std::size_t>(cell.x)];
}

WaterSurvey::Field WaterSurvey::BuildField(float cellSize, bool openSea) const
{
    // Flat water only: a waterfall's falling sheet is left out for now
    const auto IsFlat = [](const Water& w)
    {
        const auto lo = std::min({w.mTriangle[0].z, w.mTriangle[1].z, w.mTriangle[2].z});
        const auto hi = std::max({w.mTriangle[0].z, w.mTriangle[1].z, w.mTriangle[2].z});
        return hi - lo < 1.0f;
    };
    WaterMap water{};
    auto lo = glm::vec2{std::numeric_limits<float>::max()};
    auto hi = glm::vec2{std::numeric_limits<float>::lowest()};
    for (const auto& w : mWater)
    {
        if (!IsFlat(w)) continue;
        const auto t = Flat(w.mTriangle);
        water.Add(t, w.mTriangle[0].z);
        for (const auto& p : t) { lo = glm::min(lo, p); hi = glm::max(hi, p); }
    }
    Field field{};
    if (water.Empty()) return field;

    // A margin for the open sea beyond the edge of the world (and two
    // cells more, so the shore and the world's edge lie inside)
    constexpr std::size_t maxCells = 4u << 20;
    const auto Margin = [&](float size){
        return static_cast<unsigned>(std::ceil(sOceanMargin / size)) + 2u; };
    const auto Cells = [&](float size){
        return glm::uvec2{glm::ceil((hi - lo) / size)} + 2u * Margin(size); };
    while (static_cast<std::size_t>(Cells(cellSize).x) * Cells(cellSize).y > maxCells)
        cellSize *= 2.0f;
    const auto size = Cells(cellSize);
    const int width = static_cast<int>(size.x);
    const int height = static_cast<int>(size.y);
    field.mOrigin = lo - static_cast<float>(Margin(cellSize)) * cellSize;
    field.mCellSize = cellSize;
    field.mWidth = size.x;
    field.mHeight = size.y;

    // (Ocean: beyond the edge of the world, nearer to its water than its land)
    enum Kind : std::uint8_t { Unknown, Wet, Bridge, Dry, Nothing, Ocean };
    std::vector<std::uint8_t> kinds(static_cast<std::size_t>(width) * height, Unknown);
    const LandIndex land{mLand};
    const auto Index = [&](int x, int y){ return static_cast<std::size_t>(y) * width + x; };
    const auto Centre = [&](int x, int y){
        return field.mOrigin + (glm::vec2{x, y} + 0.5f) * cellSize; };
    // Water, unless an island stands in it there
    const auto IsWet = [&](glm::vec2 p){
        const auto height = water.HeightAt(p);
        return height && !land.RaisedAt(p, *height); };
    const auto KindAt = [&](int x, int y) -> Kind
    {
        if (x < 0 || y < 0 || x >= width || y >= height) return Nothing;
        auto& kind = kinds[Index(x, y)];
        if (kind == Unknown)
        {
            const auto centre = Centre(x, y);
            if (IsWet(centre)) kind = Wet;
            else
            {
                const auto label = land.LabelAt(centre);
                kind = label == "nothing" ? Nothing : label == "bridge" ? Bridge : Dry;
            }
        }
        return static_cast<Kind>(kind);
    };
    const auto Passable = [&](int x, int y){
        const auto k = KindAt(x, y); return k == Wet || k == Bridge || k == Ocean; };

    static constexpr std::array<glm::ivec2, 8> neighbours{
        glm::ivec2{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {1, -1}, {-1, 1}, {-1, -1}};
    // Water, and the bridges joined to it (water often stops under them)
    std::vector<glm::ivec2> passable{};
    {
        std::vector<glm::ivec2> stack{};
        std::vector<bool> seen(kinds.size(), false);
        // (only water here: what lies elsewhere is looked up when needed)
        for (int y = 0; y < height; y++)
        {
            for (int x = 0; x < width; x++)
            {
                if (!IsWet(Centre(x, y))) continue;
                kinds[Index(x, y)] = Wet;
                stack.emplace_back(x, y);
                seen[Index(x, y)] = true;
            }
        }
        while (!stack.empty())
        {
            const auto c = stack.back();
            stack.pop_back();
            passable.emplace_back(c);
            for (const auto& n : neighbours)
            {
                const auto m = c + n;
                if (!Passable(m.x, m.y) || seen[Index(m.x, m.y)]) continue;
                seen[Index(m.x, m.y)] = true;
                stack.emplace_back(m);
            }
        }
    }

    // Beyond the edge of the world: open sea everywhere the water there
    // reaches, around the land too (the world lies in the sea). Only where
    // the water meets the edge along a coast, not where a river runs off
    // the map (Z01: the open sea flooded its land and the hole inside it)
    const auto edgeWater = std::count_if(passable.begin(), passable.end(),
        [&](glm::ivec2 c){
            for (const auto& n : neighbours)
            {
                const auto m = c + n;
                if (m.x >= 0 && m.y >= 0 && m.x < width && m.y < height
                    && KindAt(m.x, m.y) == Nothing)
                    return true;
            }
            return false; });
    if (openSea && static_cast<float>(edgeWater) * cellSize >= sMinCoast)
    {
        std::vector<glm::ivec2> beyond{};
        std::vector<bool> seen(kinds.size(), false);
        const auto Visit = [&](glm::ivec2 c){
            for (const auto& n : neighbours)
            {
                const auto m = c + n;
                if (m.x < 0 || m.y < 0 || m.x >= width || m.y >= height
                    || seen[Index(m.x, m.y)] || KindAt(m.x, m.y) != Nothing) continue;
                seen[Index(m.x, m.y)] = true;
                beyond.emplace_back(m);
            }
        };
        for (const auto& c : passable) Visit(c);
        for (std::size_t k = 0; k < beyond.size(); k++) Visit(beyond[k]);
        for (const auto& c : beyond)
        {
            kinds[Index(c.x, c.y)] = Ocean;
            passable.emplace_back(c);
        }
        field.mHasOcean = !beyond.empty();
    }

    // Shortest distances through passable cells from the seed cells
    constexpr auto infinity = std::numeric_limits<float>::max();
    const auto Spread = [&](auto isSeed, float seedDistance)
    {
        std::vector<float> distance(kinds.size(), infinity);
        using Entry = std::pair<float, glm::ivec2>;
        const auto later = [](const Entry& a, const Entry& b){ return a.first > b.first; };
        std::priority_queue<Entry, std::vector<Entry>, decltype(later)> queue{later};
        for (const auto& c : passable)
        {
            if (!isSeed(c)) continue;
            distance[Index(c.x, c.y)] = seedDistance;
            queue.emplace(seedDistance, c);
        }
        while (!queue.empty())
        {
            const auto [d, c] = queue.top();
            queue.pop();
            if (d > distance[Index(c.x, c.y)]) continue;
            for (const auto& n : neighbours)
            {
                const auto m = c + n;
                if (!Passable(m.x, m.y)) continue;
                const auto next = d + cellSize * ((n.x != 0 && n.y != 0) ? 1.41421f : 1.0f);
                auto& known = distance[Index(m.x, m.y)];
                if (next < known) { known = next; queue.emplace(next, m); }
            }
        }
        return distance;
    };
    const auto NextTo = [&](glm::ivec2 c, Kind kind){
        return std::any_of(neighbours.begin(), neighbours.end(), [&](const auto& n){
            return KindAt(c.x + n.x, c.y + n.y) == kind; }); };
    const auto depth = Spread([&](glm::ivec2 c){ return NextTo(c, Dry); }, 0.5f * cellSize);
    const auto sea = Spread([&](glm::ivec2 c){ return KindAt(c.x, c.y) == Ocean; }, 0.0f);
    // Water that never reaches the sea flows from its waterfalls: away
    // from them below, towards them above (higher than the pools at their
    // feet)
    std::vector<bool> atFall(kinds.size(), false);
    auto poolHeight = std::numeric_limits<float>::max();
    for (const auto& c : passable)
    {
        if (kinds[Index(c.x, c.y)] != Wet) continue;
        if (!land.Near(Centre(c.x, c.y), "Waterfall", sFallReach * cellSize)) continue;
        atFall[Index(c.x, c.y)] = true;
        if (const auto height = water.HeightAt(Centre(c.x, c.y)))
            poolHeight = std::min(poolHeight, *height);
    }
    const auto fall = Spread([&](glm::ivec2 c){ return atFall[Index(c.x, c.y)]; }, 0.0f);
    // The way down a distance (towards less of it), if it has one there
    const auto Towards = [&](const std::vector<float>& distance, glm::ivec2 c)
        -> std::optional<glm::vec2>
    {
        const auto i = Index(c.x, c.y);
        const auto At = [&](int x, int y){
            if (!Passable(x, y)) return distance[i];
            const auto d = distance[Index(x, y)];
            return d == infinity ? distance[i] : d; };
        const auto slope = glm::vec2{
            At(c.x + 1, c.y) - At(c.x - 1, c.y),
            At(c.x, c.y + 1) - At(c.x, c.y - 1)};
        if (glm::length(slope) < 1e-3f) return std::nullopt;
        return -glm::normalize(slope);
    };

    const auto ToByte = [](float v){
        return static_cast<std::uint8_t>(std::lround(std::clamp(v, 0.0f, 1.0f) * 255.0f)); };
    field.mTexels.assign(kinds.size() * 4, 0);
    field.mFoam.assign(kinds.size(), 0);
    for (std::size_t i = 0; i < kinds.size(); i++)
    {
        field.mTexels[i * 4 + 2] = 128;
        field.mTexels[i * 4 + 3] = 128;
    }
    for (const auto& c : passable)
    {
        const auto i = Index(c.x, c.y);
        auto* texel = &field.mTexels[i * 4];
        texel[0] = ToByte(depth[i] == infinity ? 1.0f : depth[i] / sDepthScale);
        if (fall[i] != infinity)
            field.mFoam[i] = ToByte(1.0f - glm::smoothstep(0.0f, sFoamReach, fall[i]));
        std::optional<glm::vec2> flow{};
        if (sea[i] == infinity)
        {
            if (fall[i] == infinity) continue;
            flow = Towards(fall, c);
            const auto height = water.HeightAt(Centre(c.x, c.y));
            const bool above = height && *height > poolHeight + 2.0f * sRaised;
            if (flow && !above) flow = -*flow;
        }
        else
        {
            // 255 marks where the open sea surface is drawn: beyond the
            // edge, and a little into the world's own sea so the two overlap
            texel[1] = sea[i] <= sOceanOverlap
                ? 255
                : std::min<std::uint8_t>(254, ToByte(1.0f - glm::smoothstep(sSeaFull, sSeaNone, sea[i])));
            // Down to the sea
            flow = Towards(sea, c);
        }
        if (!flow) continue;
        texel[2] = ToByte(0.5f + 0.5f * flow->x);
        texel[3] = ToByte(0.5f + 0.5f * flow->y);
    }
    // Cells along the shore take sea and flow from the water next to them
    for (int y = 0; y < height; y++)
    {
        for (int x = 0; x < width; x++)
        {
            const auto IsPassable = [&](int i, int j){
                const auto k = kinds[Index(i, j)]; return k == Wet || k == Bridge || k == Ocean; };
            if (IsPassable(x, y)) continue;
            for (const auto& n : neighbours)
            {
                const auto m = glm::ivec2{x, y} + n;
                if (m.x < 0 || m.y < 0 || m.x >= width || m.y >= height) continue;
                if (!IsPassable(m.x, m.y)) continue;
                for (unsigned k = 1; k < 4; k++)
                    field.mTexels[Index(x, y) * 4 + k] = field.mTexels[Index(m.x, m.y) * 4 + k];
                // (no open sea surface under the land)
                field.mTexels[Index(x, y) * 4 + 1] = std::min<std::uint8_t>(
                    254, field.mTexels[Index(x, y) * 4 + 1]);
                break;
            }
        }
    }
    // The open sea surface goes on a little under the land next to it, so
    // no gap opens between it and an island's or the coast's foot (the
    // land, standing above it, hides it there)
    for (unsigned pass = 0; pass < sOceanUnderLand; pass++)
    {
        const auto before = field.mTexels;
        for (int y = 0; y < height; y++)
        {
            for (int x = 0; x < width; x++)
            {
                auto& g = field.mTexels[Index(x, y) * 4 + 1];
                if (g == 255) continue;
                const auto k = kinds[Index(x, y)];
                if (k == Wet || k == Bridge || k == Ocean) continue;
                for (const auto& n : neighbours)
                {
                    const auto m = glm::ivec2{x, y} + n;
                    if (m.x < 0 || m.y < 0 || m.x >= width || m.y >= height) continue;
                    if (before[Index(m.x, m.y) * 4 + 1] != 255) continue;
                    g = 255;
                    break;
                }
            }
        }
    }
    return field;
}

}
