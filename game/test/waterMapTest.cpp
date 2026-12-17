#include <gtest/gtest.h>

#include "game/waterMap.hpp"

namespace Game {

namespace {
// A water square 1000 units wide at the origin, as two triangles
WaterMap Square()
{
    WaterMap water{};
    water.Add({glm::vec2{0, 0}, glm::vec2{1000, 0}, glm::vec2{1000, 1000}});
    water.Add({glm::vec2{0, 0}, glm::vec2{1000, 1000}, glm::vec2{0, 1000}});
    return water;
}
}

TEST(WaterMapTest, InsideAndOutside)
{
    const auto water = Square();
    EXPECT_TRUE(water.Touches({500, 500}, 0));
    EXPECT_TRUE(water.Touches({999, 1}, 0));        // near a corner, inside
    EXPECT_FALSE(water.Touches({1100, 500}, 0));
    EXPECT_FALSE(water.Touches({-50, -50}, 0));
}

TEST(WaterMapTest, BodyRadiusReachesTheShore)
{
    const auto water = Square();
    EXPECT_TRUE(water.Touches({1015, 500}, 20));    // 15 from the edge
    EXPECT_FALSE(water.Touches({1025, 500}, 20));   // 25 from the edge
    EXPECT_TRUE(water.Touches({1010, 1010}, 20));   // 14 from the corner
}

TEST(WaterMapTest, AcrossCells)
{
    // A long thin triangle crossing many cells is found in each of them
    WaterMap water{};
    water.Add({glm::vec2{-20000, 0}, glm::vec2{20000, 0}, glm::vec2{20000, 100}});
    EXPECT_TRUE(water.Touches({19000, 50}, 0));
    EXPECT_TRUE(water.Touches({0, 1}, 0));
    EXPECT_FALSE(water.Touches({0, 500}, 0));
}

TEST(WaterMapTest, FacesSeenEdgeOnAreIgnored)
{
    WaterMap water{};
    water.Add({glm::vec2{0, 0}, glm::vec2{1000, 0}, glm::vec2{2000, 0}});
    EXPECT_TRUE(water.Empty());
}

TEST(WallMapTest, OnlyThePartAboveTheHeightBlocks)
{
    // A ramp's wall edge rising from 0 at x 0 to 200 at x 1000
    const auto part = WallMap::PartAbove({0, 0, 0}, {1000, 0, 200}, 40.0f);
    ASSERT_TRUE(part);
    WallMap walls{};
    walls.Add(*part);
    // Low at the foot: open; higher up: blocked within the radius
    EXPECT_FALSE(walls.Touches({100, 10}, 20.0f));
    EXPECT_TRUE(walls.Touches({500, 10}, 20.0f));
    EXPECT_FALSE(walls.Touches({500, 30}, 20.0f));
    // Wholly below: nothing
    EXPECT_FALSE(WallMap::PartAbove({0, 0, 0}, {10, 0, 30}, 40.0f));
}

TEST(WallMapTest, ALongStepDoesNotPassAWall)
{
    WallMap walls{};
    walls.Add({glm::vec2{0, -100}, glm::vec2{0, 100}});
    // 30 units each side: clear of the wall at both ends, not on the way
    EXPECT_FALSE(walls.Touches({-30, 0}, 20.0f));
    EXPECT_FALSE(walls.Touches({30, 0}, 20.0f));
    EXPECT_TRUE(walls.Touches({-30, 0}, {30, 0}, 20.0f));
    // Along the wall, clear of it
    EXPECT_FALSE(walls.Touches({-30, -50}, {-30, 50}, 20.0f));
    // Past its end
    EXPECT_FALSE(walls.Touches({-30, 150}, {30, 150}, 20.0f));
}

TEST(WallMapTest, TouchingAWallTheBodyMayStepAwayOrAlongNotIn)
{
    WallMap walls{};
    walls.Add({glm::vec2{0, -100}, glm::vec2{0, 100}});
    // From clear of it: not into it
    EXPECT_TRUE(walls.Blocks({-30, 0}, {-10, 0}, 20.0f));
    EXPECT_FALSE(walls.Blocks({-60, 0}, {-30, 0}, 20.0f));
    // Touching it (10 away): away and along, not nearer nor across
    EXPECT_FALSE(walls.Blocks({-10, 0}, {-40, 0}, 20.0f));
    EXPECT_FALSE(walls.Blocks({-10, 0}, {-10, 60}, 20.0f));
    EXPECT_TRUE(walls.Blocks({-10, 0}, {-5, 0}, 20.0f));
    EXPECT_TRUE(walls.Blocks({-10, 0}, {30, 0}, 20.0f));
}

}
