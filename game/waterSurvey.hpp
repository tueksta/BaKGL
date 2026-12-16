#pragma once

#include "game/waterMap.hpp"

#include <glm/glm.hpp>

#include <array>
#include <map>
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

    void AddWater(const std::string& model, const std::array<glm::vec3, 3>& triangle);
    void AddLand(const std::string& label, const Triangle& triangle);

    std::vector<Report> Run() const;

private:
    struct Water
    {
        std::string mModel;
        std::array<glm::vec3, 3> mTriangle;
    };
    struct Land
    {
        std::string mLabel;
        Triangle mTriangle;
    };

    std::vector<Water> mWater;
    std::vector<Land> mLand;
};

}
