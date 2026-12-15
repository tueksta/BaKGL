#include "app/mouselook.hpp"

#include <glm/gtc/constants.hpp>

#include <algorithm>

namespace {

// Radians per window point at sensitivity 1
constexpr float sRadiansPerPoint = 0.0025f;
// Highest tilt up or down (about 89 degrees)
constexpr float sMaxTilt = 1.55f;

}

Mouselook::Mouselook(bool enabled, float sensitivity)
:
    mEnabled{enabled},
    mSensitivity{sensitivity},
    mWanted{true},
    mCaptured{false},
    mLastPosition{}
{}

void Mouselook::SetEnabled(bool enabled)
{
    mEnabled = enabled;
    mWanted = true;
}

bool Mouselook::IsEnabled() const
{
    return mEnabled;
}

bool Mouselook::IsCaptured() const
{
    return mCaptured;
}

void Mouselook::Release()
{
    mWanted = false;
}

void Mouselook::Capture()
{
    mWanted = true;
}

std::optional<bool> Mouselook::Update(bool inMainView)
{
    const auto capture = mEnabled && mWanted && inMainView;
    if (capture == mCaptured)
    {
        return std::nullopt;
    }
    mCaptured = capture;
    // The pointer jumps when it is captured or freed: start afresh
    mLastPosition.reset();
    return mCaptured;
}

glm::vec2 Mouselook::Turn(glm::vec2 pos, glm::vec2 angle)
{
    if (!mCaptured)
    {
        return angle;
    }
    const auto last = mLastPosition.value_or(pos);
    mLastPosition = pos;
    const auto delta = (pos - last) * (sRadiansPerPoint * mSensitivity);

    // Moving right turns right (the angle grows to the left), moving up
    // tilts up
    auto tilt = angle.y;
    if (tilt > glm::pi<float>())
    {
        tilt -= glm::two_pi<float>();
    }
    tilt = std::clamp(tilt - delta.y, -sMaxTilt, sMaxTilt);
    return glm::vec2{angle.x - delta.x, tilt};
}
