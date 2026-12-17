#include "game/waterfalls.hpp"

#include "audio/loop.hpp"

#include <gtest/gtest.h>

#include <cmath>

namespace Game {

TEST(WaterfallsTest, NearestPointOnAFall)
{
    Waterfalls falls{};
    EXPECT_FALSE(falls.Nearest({0, 0, 0}));
    // A wall at y = 0 from x 0 to 1000, z 0 to 3000
    falls.Add({glm::vec3{0, 0, 0}, {1000, 0, 0}, {1000, 0, 3000}});
    falls.Add({glm::vec3{0, 0, 0}, {1000, 0, 3000}, {0, 0, 3000}});
    const auto front = falls.Nearest({500, -2000, 1000});
    ASSERT_TRUE(front);
    EXPECT_NEAR(front->x, 500, 1e-2);
    EXPECT_NEAR(front->y, 0, 1e-2);
    EXPECT_NEAR(front->z, 1000, 1e-2);
    // Past its edge: its corner
    const auto corner = falls.Nearest({2000, -100, 5000});
    EXPECT_NEAR(glm::distance(*corner, glm::vec3{1000, 0, 3000}), 0, 1e-2);
}

TEST(WaterfallsTest, LoudnessFallsOffWithDistance)
{
    EXPECT_FLOAT_EQ(WaterfallLoudness(0), 1.0f);
    EXPECT_FLOAT_EQ(WaterfallLoudness(sWaterfallNear), 1.0f);
    EXPECT_GT(WaterfallLoudness(2000), WaterfallLoudness(4000));
    EXPECT_FLOAT_EQ(WaterfallLoudness(sWaterfallReach), 0.0f);
}

}

namespace AudioA {

TEST(LoopTest, CrossfadeRunsTheEndOnIntoTheStart)
{
    // A ramp: without the fade it jumps from the end back to 0
    std::vector<float> samples(1000);
    for (std::size_t i = 0; i < samples.size(); i++) samples[i] = static_cast<float>(i);
    CrossfadeLoop(samples, 1, 100);
    ASSERT_EQ(samples.size(), 900u);
    // The first sample is (almost) the one that followed the new end
    EXPECT_NEAR(samples.front(), 900.0f, 10.0f);
    EXPECT_NEAR(samples.back(), 899.0f, 1e-3f);
}

TEST(LoopTest, RoarLoopsWithoutAClick)
{
    const auto roar = WaterfallRoar(8000, 2.0f);
    ASSERT_EQ(roar.size(), 2u * 16000u);
    for (unsigned c = 0; c < 2; c++)
    {
        const auto wrap = std::abs(roar[c] - roar[roar.size() - 2 + c]);
        // No bigger than an ordinary step from one sample to the next
        double steps = 0;
        for (std::size_t f = 1; f < 16000; f++)
            steps += std::abs(roar[f * 2 + c] - roar[(f - 1) * 2 + c]);
        EXPECT_LT(wrap, 4.0 * steps / 15999.0);
    }
}

TEST(LoopTest, PanFavoursTheNearEar)
{
    const auto [l, r] = PanGains(1.0f);
    EXPECT_LT(l, r);
    EXPECT_EQ(r, 255);
    EXPECT_GT(l, 0);
    const auto [cl, cr] = PanGains(0.0f);
    EXPECT_EQ(cl, cr);
}

}
