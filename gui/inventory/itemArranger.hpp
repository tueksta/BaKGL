#pragma once

#include "bak/inventoryGrid.hpp"

#include "com/assert.hpp"
#include "com/logger.hpp"

#include "graphics/glm.hpp"

#include <glm/glm.hpp>

namespace Gui {

// Places items on an inventory screen: in a BAK::InventoryGrid, the same
// layout the room checks use (sort the items with BAK::LargerItemFirst
// first)
class ItemArranger
{
public:
    ItemArranger();

    template <typename It, typename AddItem>
    void PlaceItems(
        const It& begin,
        const It& end,
        BAK::GridCell gridSize,
        glm::vec2 slotDims,
        bool homogenousSlots,
        AddItem&& addItem)
    {
        auto grid = BAK::InventoryGrid{gridSize};
        // Items that fit nowhere (too many for the grid, e.g. old saves) go
        // after the last column instead of over other items
        unsigned overflow = 0;
        for (auto it = begin; it != end; it++)
        {
            const auto& [invIndex, itemPtr] = *it;
            ASSERT(itemPtr);
            const auto& item = *itemPtr;

            const auto cells = homogenousSlots
                ? BAK::GridCell{1, 1}
                : BAK::GetItemCells(item);
            auto slot = grid.Place(cells);
            if (!slot)
            {
                const auto k = overflow++;
                slot = BAK::GridCell{gridSize.x + 2 * (k / gridSize.y), k % gridSize.y};
            }

            mLogger.Spam() << "Item: " << item << " slot: " << *slot << "\n";
            mLogger.Spam() << "Grid:\n" << grid << "\n";

            addItem(
                invIndex,
                item,
                glm::cast<float>(*slot) * slotDims,
                glm::cast<float>(cells) * slotDims);
        }
    }

private:
    const Logging::Logger& mLogger;
};

}
