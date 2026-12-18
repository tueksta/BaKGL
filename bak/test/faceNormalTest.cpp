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
