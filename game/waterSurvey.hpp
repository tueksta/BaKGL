#pragma once

#include "game/waterMap.hpp"

#include <glm/glm.hpp>

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace Game {

// Survey of a zone's water for planning the water shader: per water model,
// its area, the height range of its surface, how far its water gets from
// the nearest shore, and what lies beyond its shore edges. Game units
// (x east, y north, height up).
//
// A water edge is shore when the point just beyond it is not water, so
// seams between water triangles or models do not count. What lies beyond
// is labelled from the land faces there: "bridge" wins (water that stops
// under a bridge), otherwise the terrain names found, joined with '+', or
// "model" for other faces, or "nothing".
class WaterSurvey
{
public:
    using Triangle = WaterMap::Triangle;

    struct Report
    {
        std::string mModel;
        unsigned mTriangles{};
        float mArea{};
        float mMinHeight{};
        float mMaxHeight{};
        // Largest distance from a water triangle's centre to the shore
        float mMaxShoreDistance{};
        // Shore edges by what lies beyond them
        std::map<std::string, unsigned> mShore{};
    };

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
    //  BA flow: direction towards the sea (x, y), 0.5 = none (water that
    //     never reaches the sea, for now)
    // Waterfalls (water that is not flat) are left out for now. Cells next
    // to water copy its sea and flow, so filtering keeps them at the shore.
    struct Field
    {
        glm::vec2 mOrigin{};
        float mCellSize{};
        unsigned mWidth{};
        unsigned mHeight{};
        std::vector<std::uint8_t> mTexels{};
        // Whether open sea lies beyond the edge of the world
        bool mHasOcean{false};

        // The texel at a point (game units); none outside the grid
        std::optional<std::array<std::uint8_t, 4>> At(glm::vec2 point) const;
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
    static constexpr float sOceanOverlap = 1200.0f;
    // and how many cells it reaches under the land next to it
    static constexpr unsigned sOceanUnderLand = 3;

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

    std::vector<Report> Run() const;
    // Cells of cellSize, or larger for a zone too large for that
    Field BuildField(float cellSize) const;

private:
    std::vector<Water> mWater;
    std::vector<Land> mLand;
};

}
