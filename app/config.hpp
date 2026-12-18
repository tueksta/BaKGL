#pragma once

#include <string>
#include <vector>

namespace Config {

struct Paths
{
    std::string mShaders{};
    std::string mSaves{};
    std::string mGameData{};
    std::string mGraphicsOverrides{};
    std::string mDialogMods{};
    std::string mLuaMods{};
};

struct Graphics
{
    float mResolutionScale{4.0};
    bool mShadows{true};
    bool mEnableImGui{true};
    bool mDebugDisableFades{false};
    bool mDebugRenderEncounters{false};
    int mDrawDistance{128000};
    // Clouds in the sky and their shadows on the land
    bool mClouds{true};
    // Brightness of the light shafts from the sun, 0 = off
    float mGodRays{3.0f};
    // How much corners and contact points darken, 0 = off, 1 = full
    float mAmbientOcclusion{0.8f};
    // Colour grading by time of day (golden hour, blue night)
    bool mColorGrading{true};
    // Distance haze of the physical atmosphere (Realistic Sky), times real
    // air: the game's views are too short for much real haze
    float mAerialPerspective{12.0f};
    // The 3D view is drawn this much larger on each side (share of its
    // size), hidden, so ambient occlusion and god rays see past its edges;
    // 0 = off. Costs about (1 + 2 x margin)^2 times the pixels.
    float mViewMargin{0.125f};
    // Hills and mountains finer, shaped by noise and with a material of rock,
    // grass and snow; false: the original faces
    bool mDetailedTerrain{true};
};

struct Logging
{
    bool mLogToFile{true};
    bool mLogTime{true};
    bool mLogColours{false};
    std::string mLogFilePath{};
    std::string mLogLevel{"DEBUG"};
    std::vector<std::string> mDisabledLoggers{};
    std::vector<std::string> mEnabledLoggers{};
};

struct Audio
{
    bool mEnableAudio{true};
    bool mEnableBackgroundSounds{true};
    // Average seconds between daytime outdoor sounds (e.g. birds)
    double mBackgroundSoundInterval{6.0};
    // Seconds before the same background sound may play again
    double mBackgroundSoundGap{5.0};
    // The waterfalls' roar near them (0 = off)
    double mWaterfallVolume{1.0};
    std::string mMidiPlayer{"ADLMIDI"};
};

struct Game
{
    bool mAdvanceTime{true};
    double mCombatSpeed{1.0};
    bool mClipEnabled{false};
    // Walk on river banks (only the water itself blocks); false: the
    // original's river outlines block banks too
    bool mWalkableRiverBanks{true};
    bool mWallSlide{true};
    // Mouselook (also on the preferences screen) and its speed
    bool mMouselook{true};
    double mMouseSensitivity{1.0};
    // Sky from the physically based atmosphere (also on the preferences
    // screen as Realistic Sky); false: the simple model
    bool mPhysicalAtmosphere{true};
    // Water with moving waves; false: still water
    bool mAnimatedWater{true};
    bool mNonRotatingMap{false};
    // Field of view relative to the zone's own (scroll wheel), widest by default
    double mFovZoom{1.8};
    // Looking up (+) or down (-) in degrees
    double mCameraPitch{4.0};
    // At launch, load the most recent save instead of showing the menu
    bool mResumeLastSave{true};
    double mMoveUnitsPerSecond{6400.0};
};

struct Config
{
    Paths mPaths{};
    Graphics mGraphics{};
    Logging mLogging{};
    Audio mAudio{};
    Game mGame{};
};

Config LoadConfig(std::string path);

// Write a single Game setting back into an existing config file, leaving
// the rest of the file (including comments and layout) untouched
void SaveNonRotatingMap(const std::string& path, bool nonRotatingMap);
// Same for any Game setting with a number or true/false value
void SaveGameSetting(const std::string& path, const std::string& key, const std::string& value);

}
