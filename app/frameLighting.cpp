#include "app/frameLighting.hpp"

#include "bak/constants.hpp"
#include "bak/palette.hpp"
#include "bak/worldFactory.hpp"

#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>

namespace Celestial {

namespace {
// Game seconds in a day, and from midnight to sunrise
constexpr double sDay = 43200.0;
constexpr double sSunrise = 7200.0;
constexpr double sSunset = 36000.0;
// Sky light while the sun is up never drops below this
constexpr float sTwilight = 0.22f;
// For the lighting the sun stays at least 10 degrees high, so slopes never
// get grazing light with long, jagged shadows
constexpr float sMinLightHeight = 0.17365f; // sin 10 degrees
}

FrameLighting ComputeFrameLighting(const FrameLightingInput& input)
{
    constexpr auto twoPi = std::numbers::pi * 2.0;
    const auto& world = input.mWorld;
    auto result = FrameLighting{};
    auto& light = result.mLight;
    auto& sky = result.mSky;

    const double timeOfDay = static_cast<double>(input.mWorldTime % static_cast<std::uint64_t>(sDay));
    const double sinceSunrise = timeOfDay - sSunrise;
    const bool isNight = timeOfDay < sSunrise || timeOfDay > sSunset;
    const double days = static_cast<double>(input.mWorldTime) / sDay;

    // The sun crosses the sky in a real arc, like in spring: it rises due
    // east, stands in the south at noon (as high as 90 degrees minus the
    // world's sun tilt) and sets due west. The arc is a circle tilted
    // towards the south (+z) by that angle.
    const auto sunArc = sinceSunrise * (twoPi / (28800 * 2));
    const auto sunTilt = static_cast<double>(world.mSunTilt);
    // Towards the sun, true position (below the horizon at night)
    const auto trueSun = glm::vec3{
        std::cos(sunArc),
        std::sin(sunArc) * std::cos(sunTilt),
        std::sin(sunArc) * std::sin(sunTilt)};
    auto lightSun = trueSun;
    if (lightSun.y < sMinLightHeight)
    {
        auto flat = glm::vec2{lightSun.x, lightSun.z};
        flat = glm::length(flat) > 1e-4f ? glm::normalize(flat) : glm::vec2{1, 0};
        const auto across = std::sqrt(1.0f - sMinLightHeight * sMinLightHeight);
        lightSun = glm::vec3{flat.x * across, sMinLightHeight, flat.y * across};
    }

    // Day and night blend smoothly with the sun's true height (sine of its
    // elevation, below 0 under the horizon) instead of switching at 6:00
    // and 20:00:
    //  - direct sunlight fades in and out around sunrise and sunset
    //  - the light from the sky never drops below a twilight level while
    //    the sun is up, and crossfades to moonlight while the sun sinks to
    //    about 12 degrees below the horizon
    const auto sunHeight = static_cast<float>(std::sin(sunArc));
    const auto sunY = trueSun.y;
    const auto directLight = glm::smoothstep(-0.02f, 0.12f, sunY);
    const auto dayAmount = glm::smoothstep(-0.2f, 0.0f, sunY);
    const auto nightAmount = 1.0f - dayAmount;
    result.mSunHeight = sunY;
    result.mDirectLight = directLight;
    result.mDayAmount = dayAmount;

    // x points east. Morning light travels west (-x), so the sun rises in
    // the east and sets in the west. (Once the sun is down there is no
    // direct light, the direction no longer matters.)
    light.mDirection = sunY < -0.05f
        ? glm::vec3{-std::cos(sunArc), .1, 0}
        : -lightSun;
    // Daylight level (scales the sky, fog and direct light)
    const float ambient = std::max(sunHeight, sTwilight) * dayAmount;

    // The sky: the sun with its true height, how far the sky has turned (0
    // at sunrise, pi at sunset, 2 pi at the next sunrise; the night is
    // shorter than the day), the moons and planets
    sky.mSunDirection = trueSun;
    sky.mSkyAngle = static_cast<float>(isNight
        ? std::numbers::pi + std::numbers::pi
            * std::fmod(timeOfDay - sSunset + sDay, sDay) / 14400.0
        : std::numbers::pi * sinceSunrise / 28800.0);
    sky.mBodies = PlaceBodies(world, days, sky.mSkyAngle, sky.mSunDirection, sky.mMoonLight);
    sky.mCompanionDirection = CompanionDirection(sky.mSunDirection, days);

    // Moonlight: cool and blue, no shadows at night, dimmer than the
    // twilight before it. Harsher light under a hotter sun: darker shade by
    // day.
    const auto moonAmbient = (0.03f + 0.07f * sky.mMoonLight) * world.mNightTint;
    light.mAmbientColor = glm::mix(
        moonAmbient,
        glm::vec3{std::max(sunHeight, sTwilight) * world.mAmbientScale},
        dayAmount);
    // The air for the physical sky and haze (Realistic Sky; none underground)
    const auto physicalAir = input.mPhysicalAtmosphere && !input.mUnderground;
    const auto air = AtmosphereFor(world, input.mSkyTint);
    // Redder while the sun is low: through the air (physical), or by the time
    // of day (simple model)
    const auto sunColor = physicalAir
        ? SunTransmittance(air, std::max(trueSun.y, 0.0f))
            / glm::max(SunTransmittance(air, 1.0f), glm::vec3{1e-4f})
        : glm::vec3{
            1.,
            std::sin(sinceSunrise * (twoPi / (57600 * 2))),
            std::sin(sinceSunrise * (twoPi / (57600 * 2)))};
    light.mDiffuseColor = ambient * directLight * sunColor;
    // Harsher light under a hotter sun: cooler direct light
    light.mDiffuseColor *= world.mDaylightTint * (2.0f - world.mAmbientScale);
    light.mSpecularColor = ambient * directLight * sunColor;
    if (world.mDuskStrength > 0.0f && !physicalAir)
    {
        // Blood red light on the land while the sun is low (the physical air
        // reddens it by itself)
        const auto low = (1.0f - glm::smoothstep(0.0f, 0.4f, sunY)) * (1.0f - nightAmount);
        const auto red = glm::vec3{1.0f, 0.45f, 0.35f};
        light.mDiffuseColor *= glm::mix(glm::vec3{1.0f}, red, low);
        light.mAmbientColor *= glm::mix(glm::vec3{1.0f}, red, low * 0.7f);
    }
    // Heat shimmer at midday
    light.mHeatShimmer = world.mHeatShimmer * glm::smoothstep(0.3f, 0.7f, sunY);
    light.mTime = static_cast<float>(input.mSeconds);

    // Clouds: the cover changes from day to day, the wind moves them. Their
    // shadows fade out with the sun and are off at night and underground.
    light.mClouds.mCover = CloudCover(world, days);
    if (input.mDome)
    {
        const auto& dome = *input.mDome;
        light.mClouds.mDomeCentre = dome.mCentre;
        light.mClouds.mDomeRadii = dome.mRadii;
        light.mClouds.mScale = dome.mCloudScale;
        // Wind in proportion to the cloud size, so the clouds seem to move
        // at the same speed on any dome
        light.mClouds.mOffset = -world.mWind * light.mTime * (dome.mCloudScale / 250.0f);
    }
    light.mCloudShadow = input.mUnderground ? 0.0f : glm::smoothstep(0.05f, 0.25f, sunY);
    light.mSnow = input.mSnow;

    // Distance haze has the colour of the horizon (seen side on to the
    // sun), so far hills fade into the sky
    sky.mBrightness = std::sqrt(std::clamp(ambient, 0.0f, 1.0f));
    sky.mTint = input.mSkyTint;
    light.mFogColor = glm::min(
        HorizonColor(world, sky.mSunDirection, sky.mBrightness) * sky.mTint,
        glm::vec3{1});

    // The rest of the sky is the world's
    sky.mBetaRayleigh = world.mBetaRayleigh;
    sky.mBetaOzone = world.mBetaOzone;
    sky.mBetaMie = world.mBetaMie;
    sky.mSunAirOffset = world.mSunAirOffset;
    sky.mDuskColor = world.mDuskColor;
    sky.mDuskStrength = world.mDuskStrength;
    sky.mExoticNight = world.mExoticNight;
    sky.mSunRadius = world.mSunRadius;
    sky.mSunColor = world.mSunColor;
    sky.mCoronaColor = world.mCoronaColor;
    sky.mCompanionRadius = world.mCompanionRadius;
    sky.mCompanionColor = world.mCompanionColor;
    sky.mClouds = light.mClouds;
    sky.mPhysical = input.mPhysicalAtmosphere;
    sky.mAtmosphere = air;

    light.mPhysicalAir = physicalAir;
    light.mAir = air;
    light.mAirKmPerUnit = sKmPerWorldUnit * input.mAerialPerspective;
    light.mAirDay = dayAmount;
    light.mAirSunDirection = trueSun;

    return result;
}

glm::vec3 SunTransmittance(const Graphics::AtmosphereParams& air, float sunHeight)
{
    // As in shaders/atmosphere.glsl: km, from 200 m above the ground
    constexpr float planet = 6360.0f;
    constexpr float top = 6460.0f;
    constexpr float start = planet + 0.2f;
    const auto mu = std::clamp(sunHeight, -1.0f, 1.0f);
    const auto origin = glm::vec2{0.0f, start};
    const auto dir = glm::vec2{std::sqrt(std::max(1.0f - mu * mu, 0.0f)), mu};
    // Below the horizon the planet is in the way
    const auto b = glm::dot(origin, dir);
    if (b < 0.0f && b * b - (start * start - planet * planet) >= 0.0f)
        return glm::vec3{0.0f};
    const auto length = -b + std::sqrt(b * b - (start * start - top * top));
    constexpr int steps = 40;
    const auto dt = length / steps;
    auto depth = glm::vec3{0.0f};
    for (int i = 0; i < steps; ++i)
    {
        const auto height = glm::length(origin + dir * ((i + 0.5f) * dt)) - planet;
        const auto r = std::exp(-height / air.mRayleighHeight);
        const auto m = std::exp(-height / air.mMieHeight);
        const auto o = std::max(0.0f, 1.0f - std::abs(height - 25.0f) / 15.0f);
        depth += (air.mRayleighScattering * r + air.mMieExtinction * m
            + air.mOzoneAbsorption * o) * dt;
    }
    return glm::exp(-depth);
}

Graphics::AtmosphereParams AtmosphereFor(const World& world, glm::vec3 tint)
{
    const auto& midkemia = Midkemia();
    // Midkemia's simple model has Earth's colour ratios, so Earth's values
    // fit it; other worlds scale them by their own
    const auto earth = Graphics::AtmosphereParams{};
    const auto Ratio = [](glm::vec3 a, glm::vec3 b){ return a / glm::max(b, glm::vec3{1e-6f}); };
    auto params = earth;
    // Tint the air, keeping its brightness
    const auto tintLuminance = glm::dot(tint, glm::vec3{0.2126f, 0.7152f, 0.0722f});
    const auto airTint = tintLuminance > 0.0f ? tint / tintLuminance : glm::vec3{1.0f};
    params.mRayleighScattering = earth.mRayleighScattering
        * Ratio(world.mBetaRayleigh, midkemia.mBetaRayleigh) * airTint;
    const auto mieRatio = Ratio(world.mBetaMie, midkemia.mBetaMie);
    params.mMieScattering = earth.mMieScattering * mieRatio;
    params.mMieExtinction = earth.mMieExtinction * mieRatio;
    params.mOzoneAbsorption = earth.mOzoneAbsorption
        * Ratio(world.mBetaOzone, midkemia.mBetaOzone);
    return params;
}

glm::vec3 PaletteSkyTint(const BAK::Palette& palette)
{
    // Average of indices 232 to 238 in Z01.PAL, as 8 bit colour
    constexpr auto zone1Sky = glm::vec3{13.4f, 89.7f, 133.7f} / 255.0f;
    auto zoneSky = glm::vec3{0};
    for (unsigned i = 232; i <= 238; ++i)
        zoneSky += glm::vec3{palette.GetColor(i)};
    zoneSky /= 7.0f;
    if (glm::length(zoneSky) < 0.01f) return glm::vec3{1};
    const auto ratio = (zoneSky / glm::length(zoneSky))
        / (zone1Sky / glm::length(zone1Sky));
    // Keep the physical sky recognisable: limit and soften the shift
    return glm::vec3{1} + 0.7f * (glm::clamp(ratio, glm::vec3{0.5f}, glm::vec3{2.0f}) - glm::vec3{1});
}

std::optional<CloudDome> CloudDomeForZone(const BAK::WorldTileStore& tiles, float cloudSize)
{
    // The zone's extent from its tiles (64000 game units each, world x =
    // game x / 100, world z = -game y / 100)
    constexpr auto size = BAK::gTileSize / BAK::gWorldScale;
    auto lo = glm::vec2{std::numeric_limits<float>::max()};
    auto hi = glm::vec2{std::numeric_limits<float>::lowest()};
    for (const auto& tile : tiles.GetTiles())
    {
        const auto t = glm::vec2{tile.GetTile()} * size;
        lo = glm::min(lo, glm::vec2{t.x, -(t.y + size)});
        hi = glm::max(hi, glm::vec2{t.x + size, -t.y});
    }
    if (lo.x > hi.x) return std::nullopt;
    return MakeCloudDome(lo, hi, cloudSize);
}

}
