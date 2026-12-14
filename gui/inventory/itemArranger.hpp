#pragma once

#include "com/assert.hpp"
#include "com/logger.hpp"

#include "graphics/glm.hpp"

#include <glm/glm.hpp>

#include <algorithm>
#include <functional>
#include <iostream>
#include <optional>

namespace Gui {

class Grid
{
public:
    Grid(
        unsigned columns,
        unsigned rows);

    // The first place, column by column, where an item of this size fits
    std::optional<glm::vec<2, unsigned>> FindSlot(
        unsigned columns,
        unsigned rows) const;

    void Occupy(
        glm::vec<2, unsigned> slot,
        unsigned columns,
        unsigned rows);

    const auto& GetGrid() const;
    bool Get(unsigned column, unsigned row) const;

private:
    unsigned mColumns;
    unsigned mRows;

    std::vector<std::vector<bool>> mGrid;
};

std::ostream& operator<<(std::ostream& os, const Grid& grid);

class ItemArranger
{
public:
    ItemArranger();

    template <typename It, typename AddItem>
    void PlaceItems(
        const It& begin,
        const It& end,
        unsigned columns,
        unsigned rows,
        glm::vec2 slotDims,
        bool homogenousSlots,
        AddItem&& addItem)
    {
        const auto GetSlotDims = [&](const auto& item){
            if (homogenousSlots)
                return slotDims;

            switch (item.GetObject().mImageSize)
            {
            case 1:
                return slotDims;
            case 2:
                return slotDims * glm::vec2{2, 1};
            case 4: 
                return slotDims * glm::vec2{2, 2};
            default:
                ASSERT(false);
                return slotDims;
            }
        };

        auto grid = Grid{columns, rows};

        // Size of an item in slots
        const auto GetSlots = [&](const auto& item) -> glm::vec<2, unsigned>
        {
            if (homogenousSlots) return {1, 1};
            switch (item.GetObject().mImageSize)
            {
            case 2: return {2, 1};
            case 4: return {2, 2};
            default: return {1, 1};
            }
        };

        // Items that fit nowhere (too many for the grid) go after the last
        // column instead of over other items
        unsigned overflow = 0;
        for (auto it = begin; it != end; it++)
        {
            ASSERT(it != end);
            const auto& [invIndex, itemPtr] = *it;

            ASSERT(itemPtr);
            const auto& item = *itemPtr;

            const auto size = GetSlots(item);
            auto slot = grid.FindSlot(size.x, size.y);
            if (slot)
                grid.Occupy(*slot, size.x, size.y);
            else
            {
                const auto k = overflow++;
                slot = glm::vec<2, unsigned>{columns + 2 * (k / rows), k % rows};
            }
            const auto itemPos = glm::cast<float>(*slot) * slotDims;

            mLogger.Spam() << "Item: " << item << " slot: " << *slot << "\n";
            mLogger.Spam() << "Grid:\n" << grid << "\n";

            addItem(invIndex, item, itemPos, GetSlotDims(item));
        }
    }

private:
    const Logging::Logger& mLogger;
};

}
