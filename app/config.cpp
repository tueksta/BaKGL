#include "app/config.hpp"

#include "com/json.hpp"

#include <filesystem>
#include <iostream>
#include <fstream>
#include <regex>
#include <sstream>

namespace Config {

Paths LoadPaths(const nlohmann::json& config)
{
    Paths paths{};
    if (config.contains("Paths"))
    {
        const auto& c = config["Paths"];
        paths.mShaders = c.value("Shaders", "");
        paths.mSaves = c.value("Saves", "");
        paths.mGameData = c.value("GameData", "");
        paths.mGraphicsOverrides = c.value("GraphicsOverrides", "");
        paths.mDialogMods = c.value("DialogMods", "");
        paths.mLuaMods = c.value("LuaMods", "");
    }
    return paths;
}

Graphics LoadGraphics(const nlohmann::json& config)
{
    Graphics graphics{};
    if (config.contains("Graphics"))
    {
        const auto& c = config["Graphics"];
        graphics.mResolutionScale = c.value("ResolutionScale", 4.0);
        graphics.mShadows = c.value("EnableShadows", true);
        graphics.mEnableImGui = c.value("EnableImGui", true);
        graphics.mDebugDisableFades = c.value("DebugDisableFades", false);
        graphics.mDebugRenderEncounters = c.value("DebugRenderEncounters", false);
        graphics.mDrawDistance = c.value("DrawDistance", 128000);
        graphics.mClouds = c.value("Clouds", true);
        graphics.mGodRays = c.value("GodRays", 3.0f);
        graphics.mAmbientOcclusion = c.value("AmbientOcclusion", 0.8f);
        graphics.mColorGrading = c.value("ColorGrading", true);
        graphics.mAerialPerspective = c.value("AerialPerspective", 12.0f);
        graphics.mViewMargin = c.value("ViewMargin", 0.125f);
        graphics.mDetailedTerrain = c.value("DetailedTerrain", true);
    }
    return graphics;
}

Logging LoadLogging(const nlohmann::json& config)
{
    Logging logging{};
    if (config.contains("Logging"))
    {
        const auto& c = config["Logging"];
        logging.mLogToFile = c.value("LogToFile", true);
        logging.mLogFilePath = c.value("LogFilePath", "");
        logging.mLogLevel = c.value("LogLevel", "Debug");
        if (c.contains("DisabledLoggers"))
        {
            for (const auto& logger : c["DisabledLoggers"])
            {
                logging.mDisabledLoggers.emplace_back(logger);
            }
        }
        if (c.contains("EnabledLoggers"))
        {
            for (const auto& logger : c["EnabledLoggers"])
            {
                logging.mEnabledLoggers.emplace_back(logger);
            }
        }
    }
    return logging;
}

Audio LoadAudio(const nlohmann::json& config)
{
    Audio audio{};
    if (config.contains("Audio"))
    {
        const auto& c = config["Audio"];
        audio.mEnableAudio = c.value("EnableAudio", true);
        audio.mEnableBackgroundSounds = c.value("EnableBackgroundSounds", true);
        audio.mBackgroundSoundInterval = c.value("BackgroundSoundInterval", 6.0);
        audio.mBackgroundSoundGap = c.value("BackgroundSoundGap", 5.0);
        audio.mWaterfallVolume = c.value("WaterfallVolume", 1.0);
        audio.mMidiPlayer = c.value("MidiPlayer", "ADLMIDI");
    }
    return audio;
}

Game LoadGame(const nlohmann::json& config)
{
    Game game{};
    if (config.contains("Game"))
    {
        const auto& c = config["Game"];
        game.mAdvanceTime = c.value("AdvanceTime", true);
        game.mCombatSpeed = c.value("CombatSpeed", 1.0);
        game.mClipEnabled = c.value("ClipEnabled", false);
        game.mWalkableRiverBanks = c.value("WalkableRiverBanks", true);
        game.mWallSlide = c.value("WallSlide", true);
        game.mMouselook = c.value("Mouselook", true);
        game.mPhysicalAtmosphere = c.value("PhysicalAtmosphere", true);
        game.mAnimatedWater = c.value("AnimatedWater", true);
        game.mMouseSensitivity = c.value("MouseSensitivity", 1.0);
        game.mNonRotatingMap = c.value("NonRotatingMap", false);
        game.mFovZoom = c.value("FovZoom", 1.8);
        game.mCameraPitch = c.value("CameraPitch", 4.0);
        game.mResumeLastSave = c.value("ResumeLastSave", true);
        game.mMoveUnitsPerSecond = c.value("MoveUnitsPerSecond", 6400.0);
    }
    return game;
}


Config LoadConfig(std::string path)
{
    if (!std::filesystem::exists(path))
    {
        throw std::runtime_error("No config file at path: " + path);
    }

    std::ifstream in{};
    in.open(path, std::ios::in);

    const auto callback = nullptr;
    const bool allow_exceptions = true;
    const bool ignore_comments = true;
    auto data = nlohmann::json::parse(in, callback, allow_exceptions, ignore_comments);

    Config config{};
    config.mPaths = LoadPaths(data);
    config.mGraphics = LoadGraphics(data);
    config.mLogging = LoadLogging(data);
    config.mAudio = LoadAudio(data);
    config.mGame = LoadGame(data);

    std::cout << "Loaded config file: " << data <<"\n";

    return config;
}

void SaveGameSetting(const std::string& path, const std::string& key, const std::string& value)
{
    auto in = std::ifstream{path};
    if (!in)
    {
        std::cerr << "Could not read config file " << path << " to save " << key << "\n";
        return;
    }
    auto buffer = std::stringstream{};
    buffer << in.rdbuf();
    auto text = buffer.str();
    in.close();

    const auto existing = std::regex{"(\"" + key + R"("\s*:\s*)(true|false|-?[0-9.eE+-]+))"};
    // Replaced by hand: "$1" followed by a digit would read as group 11 etc.
    if (auto match = std::smatch{}; std::regex_search(text, match, existing))
    {
        text = match.prefix().str() + match[1].str() + value + match.suffix().str();
    }
    else
    {
        // Not in the file yet: add it at the start of the "Game" section
        const auto gameSection = std::regex{R"(("Game"\s*:\s*\{))"};
        if (!std::regex_search(text, gameSection))
        {
            std::cerr << "No \"Game\" section in " << path << ", not saving " << key << "\n";
            return;
        }
        auto section = std::smatch{};
        std::regex_search(text, section, gameSection);
        text = section.prefix().str() + section[1].str()
            + "\n        \"" + key + "\": " + value + ","
            + section.suffix().str();
    }

    auto out = std::ofstream{path, std::ios::trunc};
    if (!out)
    {
        std::cerr << "Could not write config file " << path << "\n";
        return;
    }
    out << text;
}

void SaveNonRotatingMap(const std::string& path, bool nonRotatingMap)
{
    SaveGameSetting(path, "NonRotatingMap", nonRotatingMap ? "true" : "false");
}

}
