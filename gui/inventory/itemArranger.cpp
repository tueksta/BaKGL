#include "gui/inventory/itemArranger.hpp"

namespace Gui {

Grid::Grid(
    unsigned columns,
    unsigned rows)
:
    mColumns{columns},
    mRows{rows},
    mGrid{std::invoke([&]{
        std::vector<std::vector<bool>> grid;
        for (unsigned i = 0; i < rows; i++)
            grid.emplace_back(columns, false);
        return grid;
    })}
{
}

std::optional<glm::vec<2, unsigned>> Grid::FindSlot(
    unsigned columns,
    unsigned rows) const
{
    for (unsigned c = 0; c + columns <= mColumns; c++)
    {
        for (unsigned r = 0; r + rows <= mRows; r++)
        {
            bool free = true;
            for (unsigned y = r; y < r + rows && free; y++)
                for (unsigned x = c; x < c + columns && free; x++)
                    free = !mGrid[y][x];
            if (free)
                return glm::vec<2, unsigned>{c, r};
        }
    }
    return std::nullopt;
}

void Grid::Occupy(
    glm::vec<2, unsigned> slot,
    unsigned columns,
    unsigned rows)
{
    for (unsigned r = 0; r < rows; r++)
    {
        for (unsigned c = 0; c < columns; c++)
        {
            ASSERT(slot.y + r < mRows);
            ASSERT(slot.x + c < mColumns);
            mGrid[slot.y + r][slot.x + c] = true;
        }
    }
}

const auto& Grid::GetGrid() const
{
    return mGrid;
}

bool Grid::Get(unsigned column, unsigned row) const
{
    ASSERT(row < mRows);
    ASSERT(column < mColumns);
    return mGrid[row][column];
}

std::ostream& operator<<(std::ostream& os, const Grid& grid)
{
    for (const auto& row : grid.GetGrid())
    {
        for (const auto c : row)
        {
            os << (c ? '*' : '.');
        }
        os << '\n';
    }

    return os;
}

ItemArranger::ItemArranger()
:
    mLogger{Logging::LogState::GetLogger("Gui::Inventory::ItemArranger")}
{
}

}
