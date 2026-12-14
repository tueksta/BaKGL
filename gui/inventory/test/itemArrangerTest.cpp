#include "gtest/gtest.h"

#include "bak/inventoryItem.hpp"
#include "bak/objectInfo.hpp"

#include "gui/inventory/itemArranger.hpp"

#include <glm/glm.hpp>

#include <utility>
#include <vector>

namespace Gui::Test {

// The screen puts items where the room checks expect them (same grid),
// and items that fit nowhere after the last column
TEST(ItemArrangerTest, PlacesLikeTheGrid)
{
    const auto object = [](unsigned size){
        return BAK::GameObject{.mName = "Item", .mImageSize = size, .mType = BAK::ItemType::Other}; };
    const auto armour = object(4);
    const auto sword = object(2);
    const auto small = object(1);
    const auto Make = [](const BAK::GameObject& o){
        return BAK::InventoryItem{&o, BAK::ItemIndex{0}, 1, 0, 0}; };

    auto items = std::vector<BAK::InventoryItem>{
        Make(armour), Make(armour),
        Make(sword), Make(sword), Make(sword), Make(sword), Make(sword),
        Make(small)};
    auto refs = std::vector<std::pair<BAK::InventoryIndex, const BAK::InventoryItem*>>{};
    for (unsigned i = 0; i < items.size(); i++)
        refs.emplace_back(BAK::InventoryIndex{i}, &items[i]);

    const auto slotDims = glm::vec2{40, 29};
    auto positions = std::vector<glm::vec2>{};
    auto sizes = std::vector<glm::vec2>{};
    ItemArranger{}.PlaceItems(refs.begin(), refs.end(), BAK::GridCell{5, 4}, slotDims, false,
        [&](auto, const auto&, glm::vec2 pos, glm::vec2 dims){
            positions.push_back(pos / slotDims);
            sizes.push_back(dims / slotDims);
        });

    ASSERT_EQ(positions.size(), items.size());
    EXPECT_EQ(positions[0], (glm::vec2{0, 0}));
    EXPECT_EQ(sizes[0], (glm::vec2{2, 2}));
    EXPECT_EQ(positions[1], (glm::vec2{0, 2}));
    for (unsigned i = 0; i < 4; i++)
        EXPECT_EQ(positions[2 + i], (glm::vec2{2, float(i)}));
    // The fifth sword fits nowhere: after the last column, not over others
    EXPECT_EQ(positions[6], (glm::vec2{5, 0}));
    EXPECT_EQ(positions[7], (glm::vec2{4, 0}));
}

}
