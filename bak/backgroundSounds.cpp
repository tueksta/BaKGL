#include "bak/backgroundSounds.hpp"

#include "audio/audio.hpp"
#include "bak/gameState.hpp"

#include "bak/types.hpp"
#include "com/random.hpp"

#include <optional>

namespace BAK {

namespace {

// One check: a daytime outdoor sound comes on average every
// sOutdoorChance checks
constexpr unsigned sOutdoorChance = 110;

std::optional<unsigned> UndergroundSound()
{
    if (GetRandomNumber(0, 0xfff) % 384 == 0)
    {
        return 3;
        //unsigned duration = (GetRandomNumber(0, 0xfff) % 50) + 10;
    }
    return std::nullopt;
}

unsigned NightTimeSound()
{
    //unsigned duration = (GetRandomNumber(0, 0xfff) % 54) + 10;
    return GetRandomNumber(0, 0xfff) % 100 <= 5 ? 0x5A : 0x33;
}

unsigned ZoneTwoSound()
{
    //unsigned duration = (GetRandomNumber(0, 0xfff) % 54) + 10;
    if (GetRandomNumber(0, 0xfff) % 100 <= 50)
    {
        return 0x85; // gulls
    }
    return (GetRandomNumber(0, 0xfff) % 2) + 0x35;
}

unsigned RegularSound()
{
    return (GetRandomNumber(0, 0xfff) % 3) + 0x34;
}

// One check with the original's chances: the sound to play, if any
std::optional<unsigned> ChooseBackgroundSound(GameState& gs)
{
    // Is underground...
    if (gs.GetZone().mValue > 9)
    {
        return UndergroundSound();
    }
    if (gs.GetChapter() == Chapter{8} || gs.GetZone() == ZoneNumber{6})
    {
        return std::nullopt;
    }
    if (GetRandomNumber(0, 0xfff) % sOutdoorChance != 0)
    {
        return std::nullopt;
    }
    if (!gs.ReadEventBool(0x753a))
    {
        return NightTimeSound();
    }
    if (gs.GetZone() == ZoneNumber{2})
    {
        return ZoneTwoSound();
    }
    return RegularSound();
}

}

BackgroundSounds::BackgroundSounds(double averageInterval, double sameSoundGap)
:
    mCheckInterval{averageInterval / sOutdoorChance},
    mSameSoundGap{sameSoundGap},
    mElapsed{0},
    mTime{0},
    mLastPlayed{}
{}

void BackgroundSounds::Update(GameState& gs, double elapsedSeconds)
{
    if (mCheckInterval <= 0)
        return;
    mElapsed += elapsedSeconds;
    mTime += elapsedSeconds;
    // At most a few checks per frame, so a long pause does not burst
    for (unsigned i = 0; i < 4 && mElapsed >= mCheckInterval; i++)
    {
        mElapsed -= mCheckInterval;
        const auto sound = ChooseBackgroundSound(gs);
        if (!sound)
            continue;

        // The same sound not again within the gap (others may overlap)
        const auto it = mLastPlayed.find(*sound);
        if (it != mLastPlayed.end() && mTime - it->second < mSameSoundGap)
            continue;
        mLastPlayed[*sound] = mTime;
        AudioA::GetAudioManager().PlaySound(AudioA::SoundIndex{*sound});
    }
    if (mElapsed >= mCheckInterval)
        mElapsed = 0;
}

}
