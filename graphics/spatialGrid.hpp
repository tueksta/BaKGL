#pragma once

#include "graphics/frustum.hpp"
#include "graphics/renderData.hpp"

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <unordered_map>
#include <vector>

namespace Graphics {

// The static objects of a zone sorted into a grid of cells over the
// ground (x, z). Each cell knows the box around everything in it, so a
// render pass can skip whole cells outside its view and only look at the
// objects in the cells it can see.
//
// The grid holds indices into the container it was built from. The owner
// rebuilds it when objects are added or removed. An object whose mesh
// changes later (an animation frame, a door) is marked with SetAlwaysTested:
// its cell box may no longer cover it, so it is checked on its own.
class SpatialGrid
{
public:
    template <typename Items>
    void Build(const Items& items, const RenderData& renderData)
    {
        mRenderData = &renderData;
        mItemCount = items.size();
        mCells.clear();
        mAlways.clear();
        mIsAlways.assign(items.size(), false);

        if (items.empty())
            return;

        // Bounds of all object centres on the ground
        auto lo = glm::vec2{std::numeric_limits<float>::max()};
        auto hi = glm::vec2{std::numeric_limits<float>::lowest()};
        for (const auto& item : items)
        {
            const auto& c = item.GetModelMatrix()[3];
            lo = glm::min(lo, glm::vec2{c.x, c.z});
            hi = glm::max(hi, glm::vec2{c.x, c.z});
        }

        // About 16 objects per cell, at most 64 x 64 cells
        const auto perAxis = std::clamp(
            static_cast<int>(std::sqrt(static_cast<float>(items.size()) / 16.0f)),
            1, 64);
        const auto extent = glm::max(hi - lo, glm::vec2{1e-3f});
        const auto cellSize = extent / static_cast<float>(perAxis);

        std::unordered_map<int, std::uint32_t> cellOfKey{};
        for (std::uint32_t i = 0; i < items.size(); i++)
        {
            const auto& item = items[i];
            const auto& model = item.GetModelMatrix();
            const auto centre = glm::vec3{model[3]};
            const auto radius = WorldRadius(
                model,
                renderData.GetObjectRadius(item.GetObject().first));

            if (!std::isfinite(radius))
            {
                SetAlwaysTested(i);
                continue;
            }

            const auto cx = std::clamp(static_cast<int>((centre.x - lo.x) / cellSize.x), 0, perAxis - 1);
            const auto cz = std::clamp(static_cast<int>((centre.z - lo.y) / cellSize.y), 0, perAxis - 1);
            const auto key = cz * perAxis + cx;

            auto [it, inserted] = cellOfKey.try_emplace(key, static_cast<std::uint32_t>(mCells.size()));
            if (inserted)
            {
                mCells.emplace_back(Cell{
                    glm::vec3{std::numeric_limits<float>::max()},
                    glm::vec3{std::numeric_limits<float>::lowest()},
                    {}});
            }
            auto& cell = mCells[it->second];
            cell.mMin = glm::min(cell.mMin, centre - glm::vec3{radius});
            cell.mMax = glm::max(cell.mMax, centre + glm::vec3{radius});
            cell.mItems.emplace_back(i);
        }
    }

    // Built from this render data, for this many objects
    bool IsBuiltFor(std::size_t itemCount, const RenderData& renderData) const
    {
        return mRenderData == &renderData && mItemCount == itemCount;
    }

    void Invalidate()
    {
        mRenderData = nullptr;
    }

    void SetAlwaysTested(std::uint32_t index)
    {
        if (index < mIsAlways.size() && !mIsAlways[index])
        {
            mIsAlways[index] = true;
            mAlways.emplace_back(index);
        }
    }

    // Indices of the objects in cells the frustum can see, plus the ones
    // always tested, in container order (so draw order does not change)
    void Query(const Frustum& frustum, std::vector<std::uint32_t>& out) const
    {
        out.clear();
        for (const auto& cell : mCells)
        {
            if (frustum.IntersectsBox(cell.mMin, cell.mMax))
                out.insert(out.end(), cell.mItems.begin(), cell.mItems.end());
        }
        if (!mAlways.empty())
        {
            out.insert(out.end(), mAlways.begin(), mAlways.end());
            std::sort(out.begin(), out.end());
            out.erase(std::unique(out.begin(), out.end()), out.end());
        }
        else
        {
            std::sort(out.begin(), out.end());
        }
    }

private:
    struct Cell
    {
        glm::vec3 mMin;
        glm::vec3 mMax;
        std::vector<std::uint32_t> mItems;
    };

    const RenderData* mRenderData{nullptr};
    std::size_t mItemCount{0};
    std::vector<Cell> mCells{};
    std::vector<std::uint32_t> mAlways{};
    std::vector<bool> mIsAlways{};
};

}
