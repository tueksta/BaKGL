#pragma once

#include <glm/glm.hpp>

#include <array>
#include <optional>
#include <vector>

namespace Game {

// Where the zone's waterfalls are (their faces, game units: x east, y
// north, z up), for their roar
class Waterfalls
{
public:
    using Triangle = std::array<glm::vec3, 3>;

    void Add(const Triangle& triangle) { mTriangles.emplace_back(triangle); }
    void Clear() { mTriangles.clear(); }
    bool Empty() const { return mTriangles.empty(); }

    // The point of a waterfall nearest to this one, if there are any
    std::optional<glm::vec3> Nearest(glm::vec3 point) const;

    // The nearest point on a triangle (Ericson, Real-Time Collision
    // Detection 5.1.5)
    static glm::vec3 ClosestPoint(const Triangle& t, glm::vec3 p);

private:
    std::vector<Triangle> mTriangles{};
};

// How loud a waterfall this far away (game units) roars, 0 to 1: full up
// close, silent from sWaterfallReach on
float WaterfallLoudness(float distance);
inline constexpr float sWaterfallNear = 1500.0f;
inline constexpr float sWaterfallReach = 30000.0f;

}
