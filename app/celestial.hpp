#pragma once

// Sky of each world: the air (colours of sky and dusk), the sun, and the
// moons and planets. Midkemia has three moons. Timirianya, the "strange
// sun" world (zone 9), orbits a gas giant under a hotter blue-white sun
// with an orange companion star.

#include "graphics/postProcess.hpp"
#include "graphics/renderer.hpp"

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <vector>

namespace Celestial {

struct Body
{
    double mPeriodDays;     // phase cycle, new to new
    double mPhaseOffset;    // phase on day 0
    double mMaxElevation;   // radians
    double mTilt;           // north/south offset of its path
    float mBrightness;      // light on the land when full
    float mRadius;          // radians as shown
    glm::vec3 mColor;
    float mStyle;           // 0 plain, 1 banded gas giant, 2 spotted
    double mOrbitDays{0};   // > 0: crosses the sky on its own, this fast
    bool mFixed{false};     // hangs still in the sky (the planet you orbit)
    glm::vec3 mFixedDirection{0, 1, 0};
};

struct World
{
    glm::vec3 mBetaRayleigh;
    glm::vec3 mBetaOzone;
    glm::vec3 mBetaMie;         // haze and dust
    float mSunAirOffset;        // larger: less air along low sunlight
    glm::vec3 mDuskColor;       // glow over the sky while the sun is low
    float mDuskStrength;        // 0 = none
    float mExoticNight;         // 1 = galaxy band and nebula at night
    float mSunRadius;
    glm::vec3 mSunColor;
    glm::vec3 mCoronaColor;
    float mCompanionRadius;     // 0 = none
    glm::vec3 mCompanionColor;
    std::vector<Body> mBodies;
    glm::vec3 mNightTint;       // colour of the light from moons/planets
    glm::vec3 mDaylightTint;    // colour of direct sunlight on the land
    float mAmbientScale;        // < 1: darker shadows, harsher light
    float mHeatShimmer;         // at noon
    bool mUsePaletteTint;       // tint the sky by the zone palette
    // How far the sun's path leans south (radians): noon height is 90
    // degrees minus this
    float mSunTilt{0.785f};
    // Colour of the light in the graded image (1 = neutral)
    glm::vec3 mGradeTint{1.0f};
    // Clouds: average cover (0 clear, 1 nearly overcast), how much it changes
    // from day to day, size (1 = normal) and the wind (+x = east; 1 = a
    // gentle breeze)
    float mCloudCover{0.0f};
    float mCloudVariation{0.0f};
    float mCloudSize{1.0f};
    glm::vec2 mWind{0.0f};
};

inline const World& Midkemia()
{
    static const World world{
        .mBetaRayleigh = {0.045f, 0.105f, 0.25f},
        .mBetaOzone = {0.035f, 0.07f, 0.003f},
        .mBetaMie = {0.012f, 0.012f, 0.012f},
        .mSunAirOffset = 0.035f,
        .mDuskColor = {0.0f, 0.0f, 0.0f},
        .mDuskStrength = 0.0f,
        .mExoticNight = 0.0f,
        .mSunRadius = 0.008f,
        .mSunColor = {1.0f, 1.0f, 1.0f},
        .mCoronaColor = {0.0f, 0.0f, 0.0f},
        .mCompanionRadius = 0.0f,
        .mCompanionColor = {0, 0, 0},
        .mBodies = {
            // Large Moon: 1.3x our Moon, silvery white, main moonlight
            Body{28.0, 0.35, glm::radians(55.0), 0.15, 1.0f, 0.0148f, {0.92f, 0.93f, 0.96f}, 0.0f},
            // Middle Moon: 0.8x, pale gold
            Body{19.0, 0.70, glm::radians(65.0), -0.25, 0.5f, 0.0091f, {0.95f, 0.85f, 0.62f}, 0.0f},
            // Small Moon: 0.4x, pale blue
            Body{11.0, 0.10, glm::radians(45.0), 0.35, 0.15f, 0.0045f, {0.70f, 0.80f, 1.00f}, 0.0f}},
        .mNightTint = {0.75f, 0.85f, 1.15f},
        .mDaylightTint = {1.0f, 1.0f, 1.0f},
        .mAmbientScale = 1.0f,
        .mHeatShimmer = 0.0f,
        .mUsePaletteTint = true,
        // Spring: 45 degrees high at noon, in the south
        .mSunTilt = glm::radians(45.0f),
        .mCloudCover = 0.4f,
        .mCloudVariation = 0.3f,
        .mCloudSize = 1.0f,
        // From the west, a little from the south
        .mWind = {1.0f, -0.3f}};
    return world;
}

inline const World& Timirianya()
{
    static const World world{
        // Mauve sky by day. Red dust and a gas that absorbs green and blue
        // turn the low sun blood red, and the whole sky glows crimson at
        // dusk, like the chapter 8 painting
        .mBetaRayleigh = {0.10f, 0.085f, 0.15f},
        .mBetaOzone = {0.0f, 0.18f, 0.12f},
        .mBetaMie = {0.08f, 0.03f, 0.01f},
        .mSunAirOffset = 0.1f,
        .mDuskColor = {0.9f, 0.12f, 0.03f},
        .mDuskStrength = 0.45f,
        .mExoticNight = 1.0f,
        // Hotter, larger blue-white sun with a violet corona
        .mSunRadius = 0.016f,
        .mSunColor = {0.85f, 0.92f, 1.3f},
        .mCoronaColor = {0.55f, 0.35f, 1.0f},
        // Small orange-red companion star
        .mCompanionRadius = 0.005f,
        .mCompanionColor = {1.0f, 0.45f, 0.2f},
        .mBodies = {
            // The banded gas giant this world orbits, hanging low in the
            // south, visible day and night, with phases
            Body{0.0, 0.0, 0.0, 0.0, 1.2f, 0.09f, {0.85f, 0.70f, 0.50f}, 1.0f, 0.0,
                true, glm::normalize(glm::vec3{0.35f, 0.32f, 1.0f})},
            // Rust red moon
            Body{23.0, 0.2, glm::radians(50.0), -0.2, 0.3f, 0.008f, {0.75f, 0.35f, 0.20f}, 0.0f},
            // Sulphur yellow moon with dark spots
            Body{13.0, 0.6, glm::radians(62.0), 0.3, 0.25f, 0.006f, {0.90f, 0.80f, 0.30f}, 2.0f},
            // Tiny fast moon, crosses the sky in about a game hour
            Body{3.0, 0.0, glm::radians(70.0), 0.1, 0.05f, 0.0025f, {0.80f, 0.80f, 0.85f}, 0.0f, 0.083}},
        .mNightTint = {1.0f, 0.88f, 0.75f},
        .mDaylightTint = {0.92f, 0.97f, 1.12f},
        .mAmbientScale = 0.8f,
        .mHeatShimmer = 1.0f,
        .mUsePaletteTint = false,
        // Hot world: the sun stands higher, 70 degrees at noon
        .mSunTilt = glm::radians(20.0f),
        // A warmer, redder cast over everything
        .mGradeTint = {1.06f, 0.97f, 0.93f},
        // Fewer clouds under the hot sun (tune against the chapter 8 painting)
        .mCloudCover = 0.3f,
        .mCloudVariation = 0.2f,
        .mCloudSize = 1.2f,
        .mWind = {-0.75f, 0.5f}};
    return world;
}

// Cloud cover on a given (fractional) game day: the world's average plus a
// smooth change from day to day, so some days are clear and some cloudy
inline float CloudCover(const World& world, double days)
{
    const auto hash = [](double n){
        const auto x = std::sin(n * 127.1 + 311.7) * 43758.5453;
        return static_cast<float>(x - std::floor(x));
    };
    const auto t = days * 0.8;
    const auto i = std::floor(t);
    auto f = static_cast<float>(t - i);
    f = f * f * (3.0f - 2.0f * f);
    const auto noise = hash(i) + (hash(i + 1.0) - hash(i)) * f;
    return std::clamp(
        world.mCloudCover + world.mCloudVariation * (noise * 2.0f - 1.0f),
        0.0f, 1.0f);
}

// The dome the clouds sit on, over a zone whose tiles span lo..hi (world
// units, x and z): centred on the zone, its walls 2.5 times the zone's
// half diagonal away (so even from the zone's edge they stay far), its top
// at 0.45 times that: between a flat layer and a half sphere. The clouds
// on top are spaced to look about as large as real ones from the ground.
struct CloudDome
{
    glm::vec3 mCentre;
    glm::vec2 mRadii;
    float mCloudScale;
};

inline CloudDome MakeCloudDome(glm::vec2 lo, glm::vec2 hi, float cloudSize)
{
    const auto centre = (lo + hi) * 0.5f;
    const auto halfDiagonal = glm::length(hi - lo) * 0.5f;
    const auto across = std::max(2.5f * halfDiagonal + 2000.0f, 6000.0f);
    const auto up = 0.45f * across;
    return CloudDome{
        glm::vec3{centre.x, 0.0f, centre.y},
        glm::vec2{across, up},
        1.0f * up * cloudSize};
}

// Colour grading for the time of day: a little richer by day, warm golden
// light with cooler shade while the sun is low, cool, pale blue at night.
// sunHeight: sine of the sun's true elevation; dayAmount: 1 day, 0 night.
inline Graphics::PostProcess::Grade GradeFor(const World& world, float sunHeight, float dayAmount)
{
    const auto night = 1.0f - dayAmount;
    const auto golden = (1.0f - glm::smoothstep(0.05f, 0.45f, sunHeight)) * dayAmount;
    auto grade = Graphics::PostProcess::Grade{};
    grade.mSaturation = glm::mix(1.08f, 1.18f, golden);
    grade.mSaturation = glm::mix(grade.mSaturation, 0.65f, night);
    grade.mContrast = glm::mix(0.15f, 0.05f, night);
    grade.mHighlightTint = glm::mix(glm::vec3{1.0f}, glm::vec3{1.08f, 1.0f, 0.86f}, golden);
    grade.mShadowTint = glm::mix(glm::vec3{1.0f}, glm::vec3{0.94f, 0.97f, 1.06f}, golden);
    grade.mHighlightTint = glm::mix(grade.mHighlightTint, glm::vec3{0.9f, 1.0f, 1.15f}, night);
    grade.mShadowTint = glm::mix(grade.mShadowTint, glm::vec3{0.85f, 0.95f, 1.2f}, night);
    grade.mHighlightTint *= world.mGradeTint;
    grade.mShadowTint *= world.mGradeTint;
    return grade;
}

// Snow on the land's 3D models (0 to 1): zone 6 is winter, its palette
// turns the tree sprites snow covered
inline float SnowCover(unsigned zoneNumber)
{
    return zoneNumber == 6 ? 1.0f : 0.0f;
}

inline const World& ForZone(unsigned zoneNumber)
{
    return zoneNumber == 9 ? Timirianya() : Midkemia();
}

// Same scattering model as shaders/sky.frag.glsl, evaluated for a ray just
// above the horizon at right angles to the sun: the colour of the haze
inline glm::vec3 HorizonColor(const World& world, glm::vec3 sun, float brightness)
{
    sun = glm::normalize(sun);
    const auto ray = glm::normalize(glm::vec3{-sun.z, 0.03f, sun.x + 0.0001f});
    const auto betaRayleigh = world.mBetaRayleigh;
    const auto betaMie = world.mBetaMie;
    const auto betaOzone = world.mBetaOzone;
    const auto viewAir = 1.0f / (std::max(ray.y, 0.0f) + 0.08f);
    const auto sunAir = 1.0f / (std::max(sun.y, 0.0f) + world.mSunAirOffset);
    const auto extinction = betaRayleigh + betaMie;
    const auto sunLight = glm::exp(-(extinction + betaOzone) * sunAir);
    const auto c = glm::dot(ray, sun);
    const auto phaseRayleigh = 0.75f * (1.0f + c * c);
    constexpr auto g = 0.75f;
    const auto phaseMie = 0.25f * (1.0f - g * g) / std::pow(1.0f + g * g - 2.0f * g * c, 1.5f);
    const auto viewScatter = glm::vec3{1.0f} - glm::exp(-extinction * viewAir);
    const auto inScatter = (betaRayleigh * phaseRayleigh + betaMie * phaseMie) / extinction * viewScatter;
    const auto fillColor = betaRayleigh / std::max({betaRayleigh.x, betaRayleigh.y, betaRayleigh.z});
    const auto fill = 0.05f * fillColor * viewScatter / extinction
        * ((extinction.x + extinction.y + extinction.z) / 3.0f)
        * glm::exp(-betaOzone * sunAir * 0.5f);
    const auto day = std::clamp(sun.y * 6.0f + 0.4f, 0.0f, 1.0f);
    auto sky = (sunLight * inScatter + fill) * day * brightness;
    if (world.mDuskStrength > 0.0f)
    {
        // Side on to the sun (as the ray above): the dusk glow's base level
        const auto low = 1.0f - glm::smoothstep(0.0f, 0.4f, sun.y);
        sky += world.mDuskColor * world.mDuskStrength * low
            * std::clamp(sun.y * 10.0f + 1.0f, 0.0f, 1.0f) * 0.35f;
    }
    // Exposure that keeps the colour (see ToneMap in the shader)
    const auto peak = std::max({sky.x, sky.y, sky.z}) + 1e-6f;
    sky = sky / peak * (1.0f - std::exp(-peak * 6.5f * 0.75f));
    return glm::max(sky, glm::vec3{0.01f, 0.015f, 0.035f});
}

// Positions and phases of the world's moons and planets.
// skyAngle: how far the sky has turned (0 sunrise, pi sunset).
// Returns the bodies for the sky and the light they give (moonLight).
inline std::vector<Graphics::SkyBody> PlaceBodies(
    const World& world, double days, double skyAngle, glm::vec3 sunDirection,
    float& moonLight)
{
    constexpr auto twoPi = 2.0 * std::numbers::pi;
    std::vector<Graphics::SkyBody> result{};
    moonLight = 0.0f;
    const auto sun = glm::normalize(sunDirection);
    for (const auto& body : world.mBodies)
    {
        glm::vec3 direction;
        double phase;
        if (body.mFixed)
        {
            direction = body.mFixedDirection;
            // Phase from where the sun stands: full when opposite
            const auto elongation = std::acos(std::clamp(
                static_cast<double>(glm::dot(direction, sun)), -1.0, 1.0));
            phase = elongation / twoPi;
        }
        else
        {
            phase = std::fmod(days / body.mPeriodDays + body.mPhaseOffset, 1.0);
            // Like our Moon it trails the sun by its phase; fast moons
            // circle on their own
            const double angle = body.mOrbitDays > 0
                ? twoPi * std::fmod(days / body.mOrbitDays, 1.0)
                : skyAngle - twoPi * phase;
            const double el = std::sin(angle) * body.mMaxElevation;
            direction = glm::normalize(glm::vec3{
                std::cos(angle) * std::cos(el),
                std::sin(el),
                body.mTilt * std::cos(el)});
        }
        const auto illuminated = 0.5f * (1.0f - std::cos(static_cast<float>(twoPi * phase)));
        const auto aboveHorizon = glm::smoothstep(-0.05f, 0.1f, direction.y);
        moonLight += body.mBrightness * illuminated * aboveHorizon;
        result.emplace_back(Graphics::SkyBody{
            direction, body.mRadius, body.mColor,
            static_cast<float>(phase), body.mStyle});
    }
    return result;
}

// Companion star: circles close to the sun over 40 days
inline glm::vec3 CompanionDirection(glm::vec3 sunDirection, double days)
{
    const auto sun = glm::normalize(sunDirection);
    const auto e1 = glm::normalize(glm::cross(sun, glm::vec3{0, 0, 1}) + glm::vec3{1e-5f});
    const auto e2 = glm::cross(e1, sun);
    const auto c = static_cast<float>(2.0 * std::numbers::pi * std::fmod(days / 40.0, 1.0));
    return glm::normalize(sun + 0.12f * (std::cos(c) * e1 + std::sin(c) * e2));
}

}
