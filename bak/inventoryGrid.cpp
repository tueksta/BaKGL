#include "bak/inventoryGrid.hpp"

#include "bak/inventoryItem.hpp"
#include "bak/objectInfo.hpp"

#include "com/assert.hpp"

namespace BAK {

GridCell GetItemCells(unsigned imageSize)
{
    switch (imageSize)
    {
    case 2: return {2, 1};
    case 4: return {2, 2};
    default: return {1, 1};
    }
}

GridCell GetItemCells(const InventoryItem& item)
{
    return GetItemCells(item.GetObject().mImageSize);
}

bool LargerItemFirst(const InventoryItem& left, const InventoryItem& right)
{
    return left.GetObject().mImageSize > right.GetObject().mImageSize;
}

InventoryGrid::InventoryGrid(unsigned columns, unsigned rows)
:
    mColumns{columns},
    mRows{rows},
    mCells(columns * rows, false)
{
}

std::optional<GridCell> InventoryGrid::FindSlot(GridCell size) const
{
    for (unsigned c = 0; c + size.x <= mColumns; c++)
    {
        for (unsigned r = 0; r + size.y <= mRows; r++)
        {
            bool free = true;
            for (unsigned y = r; y < r + size.y && free; y++)
                for (unsigned x = c; x < c + size.x && free; x++)
                    free = !Get(x, y);
            if (free)
                return GridCell{c, r};
        }
    }
    return std::nullopt;
}

void InventoryGrid::Occupy(GridCell slot, GridCell size)
{
    for (unsigned y = slot.y; y < slot.y + size.y; y++)
    {
        for (unsigned x = slot.x; x < slot.x + size.x; x++)
        {
            ASSERT(x < mColumns && y < mRows);
            mCells[y * mColumns + x] = true;
        }
    }
}

std::optional<GridCell> InventoryGrid::Place(GridCell size)
{
    const auto slot = FindSlot(size);
    if (slot) Occupy(*slot, size);
    return slot;
}

bool InventoryGrid::Get(unsigned column, unsigned row) const
{
    ASSERT(column < mColumns && row < mRows);
    return mCells[row * mColumns + column];
}

std::ostream& operator<<(std::ostream& os, const InventoryGrid& grid)
{
    for (unsigned r = 0; r < grid.GetRows(); r++)
    {
        for (unsigned c = 0; c < grid.GetColumns(); c++)
            os << (grid.Get(c, r) ? '*' : '.');
        os << '\n';
    }
    return os;
}

}
