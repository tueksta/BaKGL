#include "game/waterSurvey.hpp"

#include <gtest/gtest.h>

namespace Game {

namespace {

using Water = std::array<glm::vec3, 3>;
using Flat = WaterSurvey::Triangle;

// Square [x0, x1] x [y0, y1] as two triangles
void AddSquare(WaterSurvey& survey, const std::string& model, float x0, float x1, float height)
{
    survey.AddWater(model, Water{glm::vec3{x0, 0, height}, {x1, 0, height}, {x1, 100, height}});
    survey.AddWater(model, Water{glm::vec3{x0, 0, height}, {x1, 100, height}, {x0, 100, height}});
}

void AddLand(WaterSurvey& survey, const std::string& label, glm::vec2 lo, glm::vec2 hi)
{
    survey.AddLand(label, Flat{lo, {hi.x, lo.y}, hi});
    survey.AddLand(label, Flat{lo, hi, {lo.x, hi.y}});
}

}

TEST(WaterSurveyTest, LabelsWhatLiesBeyondEachShoreEdge)
{
    WaterSurvey survey{};
    AddSquare(survey, "r1", 0, 100, 5);
    AddLand(survey, "Bank", {100, 0}, {200, 100});
    AddLand(survey, "bridge", {-50, 100}, {150, 150});
    AddLand(survey, "Ground", {0, -100}, {100, 0});
    AddLand(survey, "Sand", {0, -100}, {100, 0});

    const auto reports = survey.Run();
    ASSERT_EQ(reports.size(), 1u);
    const auto& r = reports[0];
    EXPECT_EQ(r.mModel, "r1");
    EXPECT_EQ(r.mTriangles, 2u);
    EXPECT_FLOAT_EQ(r.mArea, 10000.0f);
    EXPECT_FLOAT_EQ(r.mMinHeight, 5.0f);
    EXPECT_FLOAT_EQ(r.mMaxHeight, 5.0f);
    // Triangle centres lie a third of the side from the nearest shore
    EXPECT_NEAR(r.mMaxShoreDistance, 100.0f / 3.0f, 0.01f);
    // The diagonal between the two triangles is no shore
    const std::map<std::string, unsigned> expected{
        {"Bank", 1}, {"bridge", 1}, {"Ground+Sand", 1}, {"nothing", 1}};
    EXPECT_EQ(r.mShore, expected);
}

TEST(WaterSurveyTest, SeamBetweenModelsIsNoShoreAndEdgeOnFacesCount)
{
    WaterSurvey survey{};
    AddSquare(survey, "r1", 0, 100, 0);
    AddSquare(survey, "r2", 100, 200, 10);
    // A waterfall face seen edge on, standing just beyond r2's right side
    survey.AddLand("Waterfall", Flat{glm::vec2{205, 0}, {205, 100}, {205, 100}});

    const auto reports = survey.Run();
    ASSERT_EQ(reports.size(), 2u);
    EXPECT_EQ(reports[0].mModel, "r1");
    EXPECT_EQ(reports[0].mShore.at("nothing"), 3u);
    EXPECT_FALSE(reports[0].mShore.contains("Waterfall"));
    EXPECT_EQ(reports[1].mModel, "r2");
    EXPECT_EQ(reports[1].mShore.at("Waterfall"), 1u);
    EXPECT_EQ(reports[1].mShore.at("nothing"), 2u);
    EXPECT_FLOAT_EQ(reports[1].mMinHeight, 10.0f);
    // Shore distance spans models: r1's far centre is 33.3 from its left side
    EXPECT_NEAR(reports[0].mMaxShoreDistance, 100.0f / 3.0f, 0.01f);
}

}
