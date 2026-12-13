#pragma once

#include <glm/glm.hpp>

#include <array>

namespace Graphics {

// The six planes of a view volume, taken from a view-projection matrix
// (Gribb/Hartmann). Works for perspective and orthographic projections.
// Used to skip objects that cannot be seen before any GL call is made.
class Frustum
{
public:
    static Frustum FromMatrix(const glm::mat4& m)
    {
        // glm is column major: m[col][row]
        const auto row = [&](int r){
            return glm::vec4{m[0][r], m[1][r], m[2][r], m[3][r]}; };
        const auto r0 = row(0), r1 = row(1), r2 = row(2), r3 = row(3);
        Frustum f{};
        f.mPlanes = {
            r3 + r0, // left
            r3 - r0, // right
            r3 + r1, // bottom
            r3 - r1, // top
            r3 + r2, // near
            r3 - r2  // far
        };
        for (auto& p : f.mPlanes)
        {
            const auto len = glm::length(glm::vec3{p});
            if (len > 0.0f) p /= len;
        }
        return f;
    }

    // True if the sphere is at least partly inside (conservative)
    bool IntersectsSphere(const glm::vec3& centre, float radius) const
    {
        for (const auto& p : mPlanes)
        {
            if (glm::dot(glm::vec3{p}, centre) + p.w < -radius)
                return false;
        }
        return true;
    }

    // True if the axis aligned box is at least partly inside (conservative)
    bool IntersectsBox(const glm::vec3& lo, const glm::vec3& hi) const
    {
        for (const auto& p : mPlanes)
        {
            // The corner furthest along the plane normal
            const auto corner = glm::vec3{
                p.x >= 0.0f ? hi.x : lo.x,
                p.y >= 0.0f ? hi.y : lo.y,
                p.z >= 0.0f ? hi.z : lo.z};
            if (glm::dot(glm::vec3{p}, corner) + p.w < 0.0f)
                return false;
        }
        return true;
    }

private:
    std::array<glm::vec4, 6> mPlanes{};
};

// World space bounding sphere of an object whose local bounding sphere is
// centred on its origin (all BaK models and the camera facing sprites,
// which rotate about their origin)
inline float WorldRadius(const glm::mat4& model, float localRadius)
{
    const auto sx = glm::length(glm::vec3{model[0]});
    const auto sy = glm::length(glm::vec3{model[1]});
    const auto sz = glm::length(glm::vec3{model[2]});
    return localRadius * glm::max(sx, glm::max(sy, sz));
}

}
