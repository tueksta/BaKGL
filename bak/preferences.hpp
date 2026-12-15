#pragma once

#include <cstdint>
#include <functional>

namespace BAK {

// The original game's settings, stored in KRONDOR.CFG (5 bytes) in the
// folder that holds the game data (krondor.rmf):
//   byte 0: step size   (0 small, 1 medium, 2 large)
//   byte 1: turn size   (0 small, 1 medium, 2 large)
//   byte 2: detail      (0 minimum, 1 low, 2 high, 3 maximum)
//   byte 3: text speed  (0 wait, 1 medium, 2 fast)
//   byte 4: flags       (0x01 sound, 0x02 music, 0x04 combat music,
//                        0x08 introduction, 0x10 CD music)
enum class StepTurnSize : std::uint8_t
{
    Small = 0,
    Medium = 1,
    Large = 2
};

enum class Detail : std::uint8_t
{
    Minimum = 0,
    Low = 1,
    High = 2,
    Maximum = 3
};

enum class TextSpeed : std::uint8_t
{
    Wait = 0,
    Medium = 1,
    Fast = 2
};

struct Preferences
{
    // Defaults of the original game (xBaK used Small/Small/Maximum/Wait)
    StepTurnSize mStepSize{StepTurnSize::Medium};
    StepTurnSize mTurnSize{StepTurnSize::Medium};
    Detail mDetail{Detail::High};
    TextSpeed mTextSpeed{TextSpeed::Medium};
    bool mSound{true};
    bool mMusic{true};
    bool mCombatMusic{true};
    bool mIntroduction{true};
    // Not shown on the preferences screen, but kept so we don't clobber it
    bool mCdMusic{false};
    // BaKGL's own setting, not in KRONDOR.CFG (config.json Game "Mouselook"):
    // look with the mouse, move with the keys, act on the crosshair
    bool mMouselook{true};
    // Also BaKGL's own (config.json Game "PhysicalAtmosphere"): the sky from
    // the physically based atmosphere instead of the simple model
    bool mPhysicalAtmosphere{true};

    static Preferences Defaults();
};

// The preferences currently in effect. Loaded from KRONDOR.CFG on first use.
const Preferences& GetPreferences();

// Make prefs the current preferences and write them to KRONDOR.CFG.
// Notifies the listener so the game can apply them right away.
void SetPreferences(const Preferences& prefs);

// Set the settings kept outside KRONDOR.CFG (from config.json) without
// saving or notifying
void InitExtraPreferences(bool mouselook, bool physicalAtmosphere);

// Called with the new preferences whenever they change
void SetPreferencesChangedListener(std::function<void(const Preferences&)>&& listener);

// Speed multipliers for the step size and turn size settings
float GetMoveFactor(StepTurnSize);
float GetTurnFactor(StepTurnSize);
// Fraction of the configured draw distance for the detail setting
float GetDrawDistanceFactor(Detail);

}
