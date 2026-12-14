#include "gtest/gtest.h"

#include "com/logger.hpp"
#include "gui/inventory/itemArranger.hpp"

#include <glm/glm.hpp>

namespace Gui::Test {

using Slot = glm::vec<2, unsigned>;

TEST(GridTest, FillWithSize1)
{
    const auto rows = 4;
    const auto columns = 5;

    auto grid = Grid{columns, rows};
    unsigned row = 0;
    unsigned column = 0;

    for (unsigned i = 0; i < rows * columns; i++)
    {
        const auto slot = grid.FindSlot(1, 1);
        ASSERT_TRUE(slot);
        EXPECT_EQ(*slot, (Slot{column, row}));

        EXPECT_EQ(grid.Get(column, row), false);
        grid.Occupy(*slot, 1, 1);
        EXPECT_EQ(grid.Get(column, row), true);

        if ((++row) == rows)
        {
            row = 0;
            column++;
        }
    }
    EXPECT_FALSE(grid.FindSlot(1, 1));
}

// A wide item never sticks out of the grid: two 2x2 items, four wide
// items, then a fifth wide item has no place left (only the last column
// is free)
TEST(GridTest, WideItemsStayInside)
{
    auto grid = Grid{5, 4};
    for (unsigned i = 0; i < 2; i++)
    {
        const auto slot = grid.FindSlot(2, 2);
        ASSERT_TRUE(slot);
        grid.Occupy(*slot, 2, 2);
    }
    for (unsigned i = 0; i < 4; i++)
    {
        const auto slot = grid.FindSlot(2, 1);
        ASSERT_TRUE(slot);
        EXPECT_EQ(*slot, (Slot{2, i}));
        grid.Occupy(*slot, 2, 1);
    }
    EXPECT_FALSE(grid.FindSlot(2, 1));
    const auto small = grid.FindSlot(1, 1);
    ASSERT_TRUE(small);
    EXPECT_EQ(*small, (Slot{4, 0}));
}

// A wide item skips a free cell it does not fit in
TEST(GridTest, WideItemSkipsNarrowGap)
{
    auto grid = Grid{3, 1};
    grid.Occupy(Slot{1, 0}, 1, 1);
    EXPECT_FALSE(grid.FindSlot(2, 1));
    auto wider = Grid{4, 1};
    wider.Occupy(Slot{1, 0}, 1, 1);
    const auto slot = wider.FindSlot(2, 1);
    ASSERT_TRUE(slot);
    EXPECT_EQ(*slot, (Slot{2, 0}));
}

}  // namespace
