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
