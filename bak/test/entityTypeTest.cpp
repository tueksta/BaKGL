#include "gtest/gtest.h"

#include "bak/entityType.hpp"

namespace BAK::Test {

// Branches of DialogSources::mContainerHasNoRoomForItem by context value:
// 1 character, 2/3 sack, 4 chest, 5/7 dead body, 10 shop, otherwise plain
TEST(EntityTypeTest, NoRoomDialogContext)
{
    EXPECT_EQ(GetNoRoomDialogContext(EntityType::CHEST), 4u);
    EXPECT_EQ(GetNoRoomDialogContext(EntityType::DEADBODY1), 5u);
    EXPECT_EQ(GetNoRoomDialogContext(EntityType::DEADBODY2), 5u);
    EXPECT_EQ(GetNoRoomDialogContext(EntityType::BAG), 0u);
    EXPECT_EQ(GetNoRoomDialogContext(EntityType::TOMBSTONE), 0u);
    EXPECT_EQ(GetNoRoomDialogContext(EntityType::BUILDING), 0u);
}

}
