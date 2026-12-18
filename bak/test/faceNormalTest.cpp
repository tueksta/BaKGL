#include "gtest/gtest.h"

#include "bak/worldFactory.hpp"

namespace BAK {
namespace {

void ExpectNear(glm::vec3 a, glm::vec3 b)
{
    for (int i = 0; i < 3; i++) EXPECT_NEAR(a[i], b[i], 1e-5f);
}

// As the first three corners gave it
glm::vec3 OldNormal(const std::vector<glm::vec3>& v, const std::vector<std::uint16_t>& f)
{
    return glm::normalize(glm::cross(v[f[0]] - v[f[2]], v[f[0]] - v[f[1]]));
}

TEST(FaceNormalTest, SameAsFromTheFirstCornersWhereTheyMakeOne)
{
    const std::vector<glm::vec3> v{{0, 0, 0}, {0, 0, -4}, {4, 0, -4}, {4, 0, 0}};
    const std::vector<std::uint16_t> f{0, 1, 2, 3};
    ExpectNear(FaceNormal(v, f), OldNormal(v, f));
    const std::vector<std::uint16_t> reversed{3, 2, 1, 0};
    ExpectNear(FaceNormal(v, reversed), OldNormal(v, reversed));
}

TEST(FaceNormalTest, FirstThreeCornersInALine)
{
    // A flat square with an extra corner on its first edge
    const std::vector<glm::vec3> v{{0, 0, 0}, {0, 0, -2}, {0, 0, -4}, {4, 0, -4}, {4, 0, 0}};
    const std::vector<std::uint16_t> f{0, 1, 2, 3, 4};
    const auto normal = FaceNormal(v, f);
    const std::vector<std::uint16_t> plain{0, 2, 3, 4};
    ExpectNear(normal, OldNormal(v, plain));
}

TEST(FaceNormalTest, NoAreaGivesUp)
{
    const std::vector<glm::vec3> v{{0, 0, 0}, {0, 0, -2}, {0, 0, -4}};
    ExpectNear(FaceNormal(v, {0, 1, 2}), glm::vec3{0, 1, 0});
}

}
}

namespace BAK {
namespace {

// A road 4 wide and 20 long, diagonal: the texture once across, square
// copies along it
TEST(RoadFrameTest, AlongTheRoadOnceAcrossIt)
{
    const auto d = glm::normalize(glm::vec3{1, 0, 1});
    const auto n = glm::vec3{-d.z, 0, d.x};
    const std::vector<glm::vec3> v{
        glm::vec3{10, 0, 3}, glm::vec3{10, 0, 3} + 20.0f * d,
        glm::vec3{10, 0, 3} + 20.0f * d + 4.0f * n, glm::vec3{10, 0, 3} + 4.0f * n};
    const auto frame = MakeRoadFrame(v, {0, 1, 2, 3});
    const auto a = frame.At(v[0]);
    const auto b = frame.At(v[1]);
    const auto c = frame.At(v[2]);
    EXPECT_NEAR(b.x - a.x, 5.0f, 1e-4f);   // 20 long / 4 wide
    EXPECT_NEAR(b.y - a.y, 0.0f, 1e-4f);
    EXPECT_NEAR(std::abs(c.y - b.y), 1.0f, 1e-4f);
    EXPECT_NEAR(std::min({a.y, b.y, c.y, frame.At(v[3]).y}), 0.0f, 1e-4f);
}

// Two faces of one straight road, given in opposite turn: same direction
TEST(RoadFrameTest, OneSenseAlongALine)
{
    const std::vector<glm::vec3> v{{0, 0, 0}, {0, 0, -20}, {4, 0, -20}, {4, 0, 0}};
    const auto f1 = MakeRoadFrame(v, {0, 1, 2, 3});
    const auto f2 = MakeRoadFrame(v, {3, 2, 1, 0});
    EXPECT_NEAR(glm::dot(f1.mAlong, f2.mAlong), 1.0f, 1e-5f);
}

}
}

namespace BAK {
namespace {

float Area(const std::vector<glm::vec2>& p)
{
    float a = 0.0f;
    for (unsigned i = 0; i < p.size(); i++)
    {
        const auto& u = p[i];
        const auto& v = p[(i + 1) % p.size()];
        a += u.x * v.y - v.x * u.y;
    }
    return std::abs(a) / 2.0f;
}

float Total(const std::vector<std::vector<glm::vec2>>& pieces)
{
    float a = 0.0f;
    for (const auto& p : pieces) a += Area(p);
    return a;
}

// A road 16 wide crossed by another: the earlier one loses the crossing,
// cut along the later one's edges
TEST(UncoverFacesTest, CrossingRoadsDoNotOverlap)
{
    const std::vector<glm::vec2> eastWest{{0, 0}, {100, 0}, {100, 16}, {0, 16}};
    const std::vector<glm::vec2> northSouth{{40, -30}, {56, -30}, {56, 50}, {40, 50}};
    const auto result = UncoverFaces({eastWest, northSouth}, {true, true});
    ASSERT_EQ(result.size(), 2u);
    EXPECT_NEAR(Total(result[0]), 100 * 16 - 16 * 16, 1e-2f);
    EXPECT_EQ(result[0].size(), 2u);  // west and east of the crossing
    EXPECT_NEAR(Total(result[1]), 16 * 80, 1e-2f);  // the later one whole
}

// A diagonal piece over the end of a straight one (a turn), and faces not
// taken left alone
TEST(UncoverFacesTest, TurnAndUntouched)
{
    const std::vector<glm::vec2> straight{{0, 0}, {60, 0}, {60, 16}, {0, 16}};
    const std::vector<glm::vec2> diagonal{{50, 0}, {66, 0}, {106, 40}, {90, 40}};
    const std::vector<glm::vec2> river{{0, 0}, {10, 0}, {10, 10}, {0, 10}};
    const auto result = UncoverFaces({straight, diagonal, river}, {true, true, false});
    const auto lost = 60.0f * 16.0f - Total(result[0]);
    EXPECT_GT(lost, 0.0f);
    EXPECT_LT(lost, 16.0f * 16.0f);
    EXPECT_NEAR(Total(result[2]), 100.0f, 1e-3f);
    // What remains of the straight one does not reach into the diagonal
    for (const auto& piece : result[0])
        for (const auto& p : piece)
            EXPECT_LE(p.x - p.y, 50.0f + 1e-3f);
}

TEST(UncoverFacesTest, NoOverlapNoChange)
{
    const std::vector<glm::vec2> a{{0, 0}, {10, 0}, {10, 10}, {0, 10}};
    const std::vector<glm::vec2> b{{10, 0}, {20, 0}, {20, 10}, {10, 10}};
    const auto result = UncoverFaces({a, b}, {true, true});
    EXPECT_NEAR(Total(result[0]), 100.0f, 1e-3f);
}

}
}
