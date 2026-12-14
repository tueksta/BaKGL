#include "gtest/gtest.h"

#include "bak/inventoryGrid.hpp"

namespace BAK::Test {

TEST(InventoryGridTest, FillWithSize1)
{
    auto grid = InventoryGrid{5, 4};
    // Column by column
    for (unsigned c = 0; c < 5; c++)
        for (unsigned r = 0; r < 4; r++)
        {
            const auto slot = grid.Place(GridCell{1, 1});
            ASSERT_TRUE(slot);
            EXPECT_EQ(*slot, (GridCell{c, r}));
            EXPECT_TRUE(grid.Get(c, r));
        }
    EXPECT_FALSE(grid.FindSlot(GridCell{1, 1}));
}

// Two 2x2 items and four wide items fill four columns: no place is left
// for a fifth wide item (only the last column is free), but for 1x1
TEST(InventoryGridTest, WideItemsStayInside)
{
    auto grid = InventoryGrid{5, 4};
    for (unsigned i = 0; i < 2; i++)
        ASSERT_TRUE(grid.Place(GetItemCells(4)));
    for (unsigned i = 0; i < 4; i++)
        EXPECT_EQ(grid.Place(GetItemCells(2)), (GridCell{2, i}));
    EXPECT_FALSE(grid.FindSlot(GetItemCells(2)));
    EXPECT_EQ(grid.FindSlot(GetItemCells(1)), (GridCell{4, 0}));
}

// A wide item skips a free cell it does not fit in
TEST(InventoryGridTest, WideItemSkipsNarrowGap)
{
    auto narrow = InventoryGrid{3, 1};
    narrow.Occupy(GridCell{1, 0}, GridCell{1, 1});
    EXPECT_FALSE(narrow.FindSlot(GridCell{2, 1}));

    auto wider = InventoryGrid{4, 1};
    wider.Occupy(GridCell{1, 0}, GridCell{1, 1});
    EXPECT_EQ(wider.FindSlot(GridCell{2, 1}), (GridCell{2, 0}));
}

TEST(InventoryGridTest, ItemCells)
{
    EXPECT_EQ(GetItemCells(1), (GridCell{1, 1}));
    EXPECT_EQ(GetItemCells(2), (GridCell{2, 1}));
    EXPECT_EQ(GetItemCells(4), (GridCell{2, 2}));
}

}
