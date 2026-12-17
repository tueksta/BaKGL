#include "game/waterfalls.hpp"

#include <limits>

namespace Game {

glm::vec3 Waterfalls::ClosestPoint(const Triangle& t, glm::vec3 p)
{
    const auto& a = t[0];
    const auto& b = t[1];
    const auto& c = t[2];
    const auto ab = b - a;
    const auto ac = c - a;
    const auto ap = p - a;
    const auto d1 = glm::dot(ab, ap);
    const auto d2 = glm::dot(ac, ap);
    if (d1 <= 0 && d2 <= 0) return a;
    const auto bp = p - b;
    const auto d3 = glm::dot(ab, bp);
    const auto d4 = glm::dot(ac, bp);
    if (d3 >= 0 && d4 <= d3) return b;
    const auto vc = d1 * d4 - d3 * d2;
    if (vc <= 0 && d1 >= 0 && d3 <= 0) return a + ab * (d1 / (d1 - d3));
    const auto cp = p - c;
    const auto d5 = glm::dot(ab, cp);
    const auto d6 = glm::dot(ac, cp);
    if (d6 >= 0 && d5 <= d6) return c;
    const auto vb = d5 * d2 - d1 * d6;
    if (vb <= 0 && d2 >= 0 && d6 <= 0) return a + ac * (d2 / (d2 - d6));
    const auto va = d3 * d6 - d5 * d4;
    if (va <= 0 && (d4 - d3) >= 0 && (d5 - d6) >= 0)
        return b + (c - b) * ((d4 - d3) / ((d4 - d3) + (d5 - d6)));
    const auto denominator = va + vb + vc;
    if (std::abs(denominator) < 1e-12f) return a;  // a degenerate triangle
    const auto v = vb / denominator;
    const auto w = vc / denominator;
    return a + ab * v + ac * w;
}

std::optional<glm::vec3> Waterfalls::Nearest(glm::vec3 point) const
{
    std::optional<glm::vec3> nearest{};
    auto best = std::numeric_limits<float>::max();
    for (const auto& t : mTriangles)
    {
        const auto q = ClosestPoint(t, point);
        const auto d = glm::distance(q, point);
        if (d < best) { best = d; nearest = q; }
    }
    return nearest;
}

float WaterfallLoudness(float distance)
{
    const auto t = 1.0f - glm::smoothstep(sWaterfallNear, sWaterfallReach, distance);
    // Falls off faster than linear, as loudness does with distance
    return t * t;
}

}
