#include "bak/backgroundSounds.hpp"

#include "audio/audio.hpp"
#include "bak/gameState.hpp"

#include "bak/types.hpp"
#include "com/random.hpp"

namespace BAK {

void PlayUndergroundSound() {
    if (GetRandomNumber(0, 0xfff) % 384 == 0)
    {
        AudioA::GetAudioManager().PlaySound(AudioA::SoundIndex{3});
        //unsigned duration = (GetRandomNumber(0, 0xfff) % 50) + 10;
    }
}

void PlayNightTimeSound()
{
    unsigned soundIndex;
    if (GetRandomNumber(0, 0xfff) % 100 <= 5)
    {
        soundIndex = 0x5A;
    }
    else
    {
        soundIndex = 0x33;
    }
    AudioA::GetAudioManager().PlaySound(AudioA::SoundIndex{soundIndex});
    //unsigned duration = (GetRandomNumber(0, 0xfff) % 54) + 10;
}

void PlayZoneTwoSound()
{
    unsigned soundIndex;
    if (GetRandomNumber(0, 0xfff) % 100 <= 50)
    {
        soundIndex = 0x85; // gulls
    }
    else
    {
        soundIndex = (GetRandomNumber(0, 0xfff) % 2) + 0x35;
    }
    AudioA::GetAudioManager().PlaySound(AudioA::SoundIndex{soundIndex});
    //unsigned duration = (GetRandomNumber(0, 0xfff) % 54) + 10;
}

void PlayRegularSound()
{
    unsigned soundIndex = (GetRandomNumber(0, 0xfff) % 3) + 0x34;
    AudioA::GetAudioManager().PlaySound(AudioA::SoundIndex{soundIndex});
}

namespace {

// One check: a daytime outdoor sound comes on average every
// sOutdoorChance checks
constexpr unsigned sOutdoorChance = 110;

void PlayBackgroundSounds(GameState& gs)
{
    // Is underground...
    if (gs.GetZone().mValue > 9)
    {
        PlayUndergroundSound();
    }
    else if (gs.GetChapter() != Chapter{8} && gs.GetZone() != ZoneNumber{6})
    {
        if (GetRandomNumber(0, 0xfff) % sOutdoorChance == 0)
        {
            if (!gs.ReadEventBool(0x753a))
            {
                PlayNightTimeSound();
            }
            else
            {
                if (gs.GetZone() == ZoneNumber{2})
                {
                    PlayZoneTwoSound();
                }
                else
                {
                    PlayRegularSound();
                }
            }
        }
    }
}
}

BackgroundSounds::BackgroundSounds(double averageInterval)
:
    mCheckInterval{averageInterval / sOutdoorChance},
    mElapsed{0}
{}

void BackgroundSounds::Update(GameState& gs, double elapsedSeconds)
{
    if (mCheckInterval <= 0)
        return;
    mElapsed += elapsedSeconds;
    // At most a few checks per frame, so a long pause does not burst
    for (unsigned i = 0; i < 4 && mElapsed >= mCheckInterval; i++)
    {
        mElapsed -= mCheckInterval;
        PlayBackgroundSounds(gs);
    }
    if (mElapsed >= mCheckInterval)
        mElapsed = 0;
}

}
