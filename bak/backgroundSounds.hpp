#pragma once

namespace BAK {

class GameState;

// Random outdoor, night and underground sounds. The chances per check are
// the original's; the checks run at a fixed rate, not once per frame, so
// the sounds do not come more often at a higher frame rate.
class BackgroundSounds
{
public:
    // averageInterval: seconds between the daytime outdoor sounds on
    // average (the others keep their frequency relative to these)
    explicit BackgroundSounds(double averageInterval);

    void Update(GameState&, double elapsedSeconds);

private:
    double mCheckInterval;
    double mElapsed;
};

}
