#pragma once

// How items are laid out on the inventory screens: in a grid of cells,
// biggest items first, column by column, each item in the first place it
// fits. Used both to check whether an item still fits (Inventory) and to
// draw the items (Gui::ItemArranger), so the two always agree.

#include <glm/glm.hpp>

#include <optional>
#include <ostream>
#include <vector>

namespace BAK {

class InventoryItem;

using GridCell = glm::vec<2, unsigned>;

// The visible grids of the inventory screens (columns, rows), cells of
// 40 x 29: a character's items 200 x 116 (Gui::InventoryScreen), a
// container's 294 x 121 (Gui::ContainerDisplay)
inline constexpr GridCell sCharacterGrid{5, 4};
inline constexpr GridCell sContainerGrid{7, 4};

// Size of an item in cells (its image size: 1 = one cell, 2 = two cells
// across, 4 = two by two)
GridCell GetItemCells(unsigned imageSize);
GridCell GetItemCells(const InventoryItem& item);

// Sort order for laying out: bigger items first
bool LargerItemFirst(const InventoryItem& left, const InventoryItem& right);

class InventoryGrid
{
public:
    InventoryGrid(unsigned columns, unsigned rows);
    explicit InventoryGrid(GridCell size) : InventoryGrid{size.x, size.y} {}

    // The first place, column by column, where an item of this size fits
    std::optional<GridCell> FindSlot(GridCell size) const;
    void Occupy(GridCell slot, GridCell size);
    // Finds a place and occupies it
    std::optional<GridCell> Place(GridCell size);

    bool Get(unsigned column, unsigned row) const;
    unsigned GetColumns() const { return mColumns; }
    unsigned GetRows() const { return mRows; }

private:
    unsigned mColumns;
    unsigned mRows;
    std::vector<bool> mCells;   // row by row
};

std::ostream& operator<<(std::ostream& os, const InventoryGrid& grid);

}
