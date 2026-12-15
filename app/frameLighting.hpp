#pragma once

// The light, sky and clouds for one frame, from the time of day and the
// world (Midkemia or Timirianya): where the sun and moons are, how bright
// and what colour the light is, how day and night blend, and the clouds.

#include "app/celestial.hpp"

#include "graphics/renderer.hpp"
#include "graphics/skyRenderer.hpp"

#include <glm/glm.hpp>

#include <cstdint>
#include <optional>

namespace BAK {
class Palette;
class WorldTileStore;
}

namespace Celestial {

struct FrameLightingInput
{
    const World& mWorld;
    std::uint64_t mWorldTime;       // game seconds since the start
    double mSeconds;                // real time, for the wind and heat shimmer
    bool mUnderground;
    glm::vec3 mSkyTint{1.0f};       // see PaletteSkyTint, 1 = none
    float mSnow{0.0f};              // see SnowCover
    std::optional<CloudDome> mDome; // none: no clouds
    bool mPhysicalAtmosphere{false};// Game "PhysicalAtmosphere" (Realistic Sky)
    float mAerialPerspective{12.0f};// Graphics "AerialPerspective"
};

struct FrameLighting
{
    // Everything but the fog strength (a setting of its own)
    Graphics::Light mLight{};
    Graphics::SkyState mSky{};
    float mSunHeight{0.0f};     // sine of the sun's true elevation
    float mDirectLight{0.0f};   // direct sunlight, 0 to 1
    float mDayAmount{0.0f};     // 1 by day, 0 by night
};

FrameLighting ComputeFrameLighting(const FrameLightingInput& input);

// Each zone's palette holds its sky colours at indices 232 to 238. All
// Midkemian zones share Krondor's blue; the sky is tinted by how the zone's
// sky hue differs from zone 1's (none for the Midkemian zones).
glm::vec3 PaletteSkyTint(const BAK::Palette& palette);

// The world's air in physical units (see Graphics::AtmosphereParams), from
// its simple model's values: Earth's air scaled by how the world's differs
// from Midkemia's. The zone tint (see PaletteSkyTint) colours the air.
Graphics::AtmosphereParams AtmosphereFor(const World& world, glm::vec3 tint);

// The share of sunlight that reaches the ground through the air, by colour,
// for a sun at this height (sine of its elevation); same model as the
// transmittance table in shaders/atmosphere.glsl. 0 once the sun is below
// the horizon.
glm::vec3 SunTransmittance(const Graphics::AtmosphereParams& air, float sunHeight);

// One world unit as km of air: the party's eye height (1 unit) is about
// 1.7 m. config.json Graphics "AerialPerspective" multiplies it, since the
// game's views are too short for much real haze.
inline constexpr float sKmPerWorldUnit = 0.0017f;

// The cloud dome over a zone, from the extent of its tiles
std::optional<CloudDome> CloudDomeForZone(const BAK::WorldTileStore& tiles, float cloudSize);

}
