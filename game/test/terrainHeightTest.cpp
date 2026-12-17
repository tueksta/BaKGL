#include "game/movementManager.hpp"
#include "game/systems.hpp"

#include "bak/model.hpp"

#include <gtest/gtest.h>

namespace Game {

namespace {

// A square area from lo to hi (model space = world, no rotation, scale 1)
// at a height
BAK::ClipElement Square(glm::ivec2 lo, glm::ivec2 hi, std::uint16_t height)
{
    return BAK::ClipElement{
        {BAK::ClipPoint{{-1, 0}, {lo.x, 0}}, BAK::ClipPoint{{1, 0}, {hi.x, 0}},
         BAK::ClipPoint{{0, -1}, {0, lo.y}}, BAK::ClipPoint{{0, 1}, {0, hi.y}}},
        BAK::ClipPoint{{0, 0}, {0, 0}},
        1,
        height};
}

BAK::ModelClip Clip(std::vector<BAK::ClipElement> elements)
{
    return BAK::ModelClip{{5000, 5000}, 0, true, false, std::move(elements), "test"};
}

}

TEST(TerrainHeightTest, BridgeAcrossItsGapsAndAboveTheGround)
{
    // The ground everywhere, and a bridge of two planks with a 10 unit gap
    const auto ground = Clip({Square({-4000, -4000}, {4000, 4000}, 0)});
    const auto bridge = Clip({Square({-1000, -200}, {-5, 200}, 50), Square({5, -200}, {1000, 200}, 50)});
    // (the ground first, as the order nearby areas come in is any)
    const std::vector<CollisionItem> areas{
        CollisionItem{{0, 0}, 0.0f, 1.0f, &ground, BAK::EntityType::TERRAIN},
        CollisionItem{{0, 0}, 0.0f, 1.0f, &bridge, BAK::EntityType::BRIDGE}};
    constexpr float eye = 100.0f;
    // On a plank: the bridge, not the ground found first
    EXPECT_FLOAT_EQ(TerrainHeight(areas, {-500, 0}, eye), eye + 50);
    // In the gap: still on the bridge
    EXPECT_FLOAT_EQ(TerrainHeight(areas, {0, 0}, eye), eye + 50);
    // Beside the bridge, out of reach: the ground
    EXPECT_FLOAT_EQ(TerrainHeight(areas, {-500, 600}, eye), eye);
    // Nowhere: the base
    EXPECT_FLOAT_EQ(TerrainHeight({}, {0, 0}, eye), eye);
}

TEST(TerrainHeightTest, BridgePieceWithoutHeightPointIsFlatAtItsBase)
{
    // A bridge's middle span: one piece with no height point, base 200
    const auto ground = Clip({Square({-4000, -4000}, {4000, 4000}, 0)});
    auto span = Square({-1000, -200}, {1000, 200}, 200);
    span.mHeightPoint.reset();
    const auto bridge = Clip({span});
    const std::vector<CollisionItem> areas{
        CollisionItem{{0, 0}, 0.0f, 1.0f, &ground, BAK::EntityType::TERRAIN},
        CollisionItem{{0, 0}, 0.0f, 1.0f, &bridge, BAK::EntityType::BRIDGE}};
    EXPECT_FLOAT_EQ(TerrainHeight(areas, {0, 0}, 100.0f), 300.0f);
}

}
