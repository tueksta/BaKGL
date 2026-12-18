#pragma once

#include "game/waterMap.hpp"

#include <glm/glm.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace Game {

// The zone's water and land, gathered as the zone loads, made into the
// water field the water shader reads (see Field). Game units (x east,
// y north, height up). Land faces are labelled: "bridge", a terrain name,
// or "model" for other faces.
class WaterSurvey
{
public:
    using Triangle = WaterMap::Triangle;

    // Per spot of water, in a grid over the zone's water (RGBA8 texels,
    // row by row from mOrigin, x east then y north):
    //  R  depth: distance to the nearest real shore, 0 to sDepthScale.
    //     Bridges and the edge of the world are no shore; land standing
    //     in the water (islands, rocks) is.
    //  G  sea: 1 on the open sea, fading to 0 up the rivers. Water is sea
    //     near where it runs into the edge of the world, measured along
    //     the water. Beyond the edge of the world lies open sea, wherever
    //     the water reaches out there (around the land too; to
    //     sOceanMargin, and the shader takes all beyond the grid as sea);
    //     255 exactly marks where its surface is drawn, 254 the most
    //     elsewhere.
    //  BA flow: direction (x, y) towards the sea; for water that never
    //     reaches it, away from its waterfalls below them and towards them
    //     above; 0.5 = none (still water)
    // Waterfalls' falling water (not flat) is left out. Cells next
    // to water copy its sea and flow, so filtering keeps them at the shore.
    struct Field
    {
        glm::vec2 mOrigin{};
        float mCellSize{};
        unsigned mWidth{};
        unsigned mHeight{};
        std::vector<std::uint8_t> mTexels{};
        // Foam where a waterfall comes down, 255 at its foot fading out
        // over sFoamReach along the water (R8 texels, same grid)
        std::vector<std::uint8_t> mFoam{};
        // Whether open sea lies beyond the edge of the world
        bool mHasOcean{false};

        // The texel at a point (game units); none outside the grid
        std::optional<std::array<std::uint8_t, 4>> At(glm::vec2 point) const;
        std::optional<std::uint8_t> FoamAt(glm::vec2 point) const;
    };

    static constexpr float sDepthScale = 6400.0f;
    // Land this far above the water in it is an island, not a sunken face
    static constexpr float sRaised = 50.0f;
    // Along the water from the edge of the world: all sea, then river
    static constexpr float sSeaFull = 15000.0f;
    static constexpr float sSeaNone = 30000.0f;
    // The open sea computed beyond the edge of the world (its depth is
    // the deepest by then), and how far its surface reaches into the
    // world's own sea along the water
    static constexpr float sOceanMargin = 30000.0f;
    // The least length of water along the edge of the world for open sea
    // beyond it (a river running off the map is narrower)
    static constexpr float sMinCoast = 10000.0f;
    static constexpr float sOceanOverlap = 1200.0f;
    // and how many cells it reaches under the land next to it
    static constexpr unsigned sOceanUnderLand = 3;
    // Water this many cells from a waterfall face is at the waterfall
    static constexpr float sFallReach = 2.0f;
    // How far a waterfall's foam reaches along the water
    static constexpr float sFoamReach = 1500.0f;

    struct Water
    {
        std::string mModel;
        std::array<glm::vec3, 3> mTriangle;
    };
    struct Land
    {
        std::string mLabel;
        Triangle mTriangle;
        // Its highest point (game units)
        float mTop;
    };

    void AddWater(const std::string& model, const std::array<glm::vec3, 3>& triangle);
    void AddLand(const std::string& label, const std::array<glm::vec3, 3>& triangle);

    // Cells of cellSize, or larger for a zone too large for that. With
    // openSea, the water reaching the edge of the world along a coast goes
    // on as open sea beyond it.
    Field BuildField(float cellSize, bool openSea = true) const;

private:
    std::vector<Water> mWater;
    std::vector<Land> mLand;
};

}
