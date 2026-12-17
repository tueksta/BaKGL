#include "game/waterSurvey.hpp"

#include <gtest/gtest.h>

namespace Game {

namespace {

using Water = std::array<glm::vec3, 3>;

// Square [x0, x1] x [y0, y1] as two triangles
void AddSquare(WaterSurvey& survey, const std::string& model, float x0, float x1, float height)
{
    survey.AddWater(model, Water{glm::vec3{x0, 0, height}, {x1, 0, height}, {x1, 100, height}});
    survey.AddWater(model, Water{glm::vec3{x0, 0, height}, {x1, 100, height}, {x0, 100, height}});
}

void AddLand(WaterSurvey& survey, const std::string& label, glm::vec2 lo, glm::vec2 hi,
    float height = 0.0f)
{
    survey.AddLand(label, Water{glm::vec3{lo, height}, {hi.x, lo.y, height}, {hi, height}});
    survey.AddLand(label, Water{glm::vec3{lo, height}, {hi, height}, {lo.x, hi.y, height}});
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
    survey.AddLand("Waterfall", Water{glm::vec3{205, 0, 0}, {205, 100, 0}, {205, 100, 300}});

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

namespace Game {

namespace {

void AddWaterRect(WaterSurvey& survey, glm::vec2 lo, glm::vec2 hi)
{
    survey.AddWater("w", Water{glm::vec3{lo, 0}, {hi.x, lo.y, 0}, {hi, 0}});
    survey.AddWater("w", Water{glm::vec3{lo, 0}, {hi, 0}, {lo.x, hi.y, 0}});
}

// A sea strip along the edge of the world (y < 0 is nothing), with land
// above it and at its ends, and a river running north from it with a
// bridge across that interrupts the water
WaterSurvey Delta()
{
    WaterSurvey survey{};
    AddWaterRect(survey, {0, 0}, {30000, 10000});
    AddWaterRect(survey, {14000, 10000}, {16000, 20000});
    AddWaterRect(survey, {14000, 21000}, {16000, 40000});
    AddLand(survey, "bridge", {13000, 20000}, {17000, 21000});
    AddLand(survey, "Ground", {-5000, 0}, {0, 45000});
    AddLand(survey, "Ground", {30000, 0}, {35000, 45000});
    AddLand(survey, "Ground", {0, 10000}, {14000, 45000});
    AddLand(survey, "Ground", {16000, 10000}, {30000, 45000});
    AddLand(survey, "Ground", {14000, 40000}, {16000, 45000});
    return survey;
}

}

TEST(WaterSurveyTest, FieldTellsSeaFromRiverAndFlowsToTheSea)
{
    const auto field = Delta().BuildField(400.0f);
    ASSERT_GT(field.mWidth, 0u);

    const auto sea = field.At({15000, 2000});
    ASSERT_TRUE(sea);
    EXPECT_GE((*sea)[1], 254);  // open sea
    // In the middle of the strip, 5000 from the land on three sides
    const auto middle = field.At({5000, 5000});
    EXPECT_NEAR((*middle)[0], 255.0f * 5000 / WaterSurvey::sDepthScale, 25.0f);

    const auto river = field.At({15000, 38000});
    EXPECT_EQ((*river)[1], 0);  // far up the river
    // 1000 from either bank
    EXPECT_NEAR((*river)[0], 255.0f * 1000 / WaterSurvey::sDepthScale, 12.0f);
    // Flows south, towards the sea
    EXPECT_NEAR((*river)[2], 128, 3);
    EXPECT_LT((*river)[3], 5);
}

TEST(WaterSurveyTest, BridgeIsNoShoreAndJoinsTheWater)
{
    const auto field = Delta().BuildField(400.0f);
    // Under the bridge, where the water stops: as deep as the river around
    const auto under = field.At({15000, 20500});
    const auto around = field.At({15000, 18000});
    EXPECT_NEAR((*under)[0], (*around)[0], 8);
    // Above the bridge the water still reaches the sea
    const auto above = field.At({15000, 25000});
    EXPECT_LT((*above)[3], 5);
}

TEST(WaterSurveyTest, LakeHasNoSeaAndNoFlow)
{
    WaterSurvey survey{};
    AddWaterRect(survey, {0, 0}, {4000, 4000});
    AddLand(survey, "Ground", {-2000, -2000}, {6000, 6000});
    const auto field = survey.BuildField(400.0f);
    const auto lake = field.At({2000, 2000});
    EXPECT_EQ((*lake)[1], 0);
    EXPECT_EQ((*lake)[2], 128);
    EXPECT_EQ((*lake)[3], 128);
    // Water that never reaches the edge of the world: no open sea
    EXPECT_FALSE(field.mHasOcean);
}

TEST(WaterSurveyTest, IslandIsShoreButSunkenLandIsNot)
{
    WaterSurvey survey{};
    AddWaterRect(survey, {0, 0}, {20000, 20000});
    AddLand(survey, "Ground", {-5000, -5000}, {25000, 25000}, -100);  // the sea floor
    AddLand(survey, "model", {9000, 9000}, {11000, 11000}, 800);     // an island
    const auto field = survey.BuildField(400.0f);
    // On the island: no water
    EXPECT_EQ((*field.At({10000, 10000}))[0], 0);
    // 1000 from the island, 7000 from the nearest bank
    EXPECT_NEAR((*field.At({10000, 12000}))[0], 255.0f * 1000 / WaterSurvey::sDepthScale, 12.0f);
    // Far from both: deep (capped)
    EXPECT_GT((*field.At({3000, 3000}))[0], 90);
}

TEST(WaterSurveyTest, OpenSeaBeyondTheEdgeAllAround)
{
    const auto field = Delta().BuildField(400.0f);
    // Beyond the sea's edge: open sea surface, deepening, no shore there
    const auto beyond = field.At({15000, -10000});
    ASSERT_TRUE(beyond);
    EXPECT_EQ((*beyond)[1], 255);
    EXPECT_GT((*field.At({5000, -8000}))[0], (*field.At({5000, 1000}))[0]);
    EXPECT_TRUE(field.At({15000, -25000}));
    // The world's own sea near the edge carries the surface too (overlap),
    // further in not
    EXPECT_EQ((*field.At({15000, 500}))[1], 255);
    EXPECT_EQ((*field.At({15000, 8000}))[1], 254);
    // Beyond the land's edge too: the world lies in the sea
    EXPECT_EQ((*field.At({-15000, 30000}))[1], 255);
    EXPECT_TRUE(field.mHasOcean);
}

TEST(WaterSurveyTest, OpenSeaSurfaceGoesUnderIslandsAndTheCoast)
{
    auto survey = Delta();
    AddLand(survey, "model", {14000, -16000}, {16000, -14000}, 800);  // an islet out at sea
    const auto field = survey.BuildField(400.0f);
    // Under the islet: no water, but the open sea surface (no gap at its foot)
    EXPECT_EQ((*field.At({15000, -15000}))[0], 0);
    EXPECT_EQ((*field.At({15000, -15000}))[1], 255);
    // A little under the land along the open sea too, but not far inland
    EXPECT_EQ((*field.At({-4700, 30000}))[1], 255);
    EXPECT_LT((*field.At({8000, 30000}))[1], 255);
}

}
