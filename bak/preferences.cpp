#include "bak/preferences.hpp"

#include "com/logger.hpp"
#include "com/path.hpp"

#include <array>
#include <filesystem>
#include <fstream>
#include <optional>

namespace BAK {

namespace {

constexpr auto sConfigFile = "KRONDOR.CFG";
constexpr auto sConfigSize = 5;

constexpr std::uint8_t sSoundMask        = 0x01;
constexpr std::uint8_t sMusicMask        = 0x02;
constexpr std::uint8_t sCombatMusicMask  = 0x04;
constexpr std::uint8_t sIntroductionMask = 0x08;
constexpr std::uint8_t sCdMusicMask      = 0x10;

// The settings file lives next to the game data, like in the original game.
// Search the same folders, in the same order, as the data file provider
// and use the first one that holds krondor.rmf.
std::filesystem::path GetGameDataDirectory()
{
    const auto bakDirectory = Paths::Get().GetBakDirectoryPath();
    const auto candidates = std::array{
        std::filesystem::path{"."},
        bakDirectory / "data",
        bakDirectory};

    for (const auto& dir : candidates)
    {
        auto ec = std::error_code{};
        if (std::filesystem::exists(dir / "krondor.rmf", ec)
            || std::filesystem::exists(dir / "KRONDOR.RMF", ec))
        {
            return dir;
        }
    }
    return bakDirectory;
}

std::filesystem::path GetConfigPath()
{
    const auto dir = GetGameDataDirectory();
    // Keep the spelling of an existing file on case-sensitive file systems
    if (std::filesystem::exists(dir / sConfigFile))
    {
        return dir / sConfigFile;
    }
    return dir / "krondor.cfg";
}

template <typename E>
E Clamp(std::uint8_t value, E max)
{
    return static_cast<E>(std::min(value, static_cast<std::uint8_t>(max)));
}

Preferences Decode(const std::array<std::uint8_t, sConfigSize>& bytes)
{
    auto prefs = Preferences{};
    prefs.mStepSize  = Clamp(bytes[0], StepTurnSize::Large);
    prefs.mTurnSize  = Clamp(bytes[1], StepTurnSize::Large);
    prefs.mDetail    = Clamp(bytes[2], Detail::Maximum);
    prefs.mTextSpeed = Clamp(bytes[3], TextSpeed::Fast);
    const auto flags = bytes[4];
    prefs.mSound        = flags & sSoundMask;
    prefs.mMusic        = flags & sMusicMask;
    prefs.mCombatMusic  = flags & sCombatMusicMask;
    prefs.mIntroduction = flags & sIntroductionMask;
    prefs.mCdMusic      = flags & sCdMusicMask;
    return prefs;
}

std::array<std::uint8_t, sConfigSize> Encode(const Preferences& prefs)
{
    std::uint8_t flags = 0;
    if (prefs.mSound)        flags |= sSoundMask;
    if (prefs.mMusic)        flags |= sMusicMask;
    if (prefs.mCombatMusic)  flags |= sCombatMusicMask;
    if (prefs.mIntroduction) flags |= sIntroductionMask;
    if (prefs.mCdMusic)      flags |= sCdMusicMask;
    return {
        static_cast<std::uint8_t>(prefs.mStepSize),
        static_cast<std::uint8_t>(prefs.mTurnSize),
        static_cast<std::uint8_t>(prefs.mDetail),
        static_cast<std::uint8_t>(prefs.mTextSpeed),
        flags};
}

std::optional<Preferences> LoadFromOwnFile()
{
    const auto path = GetConfigPath();
    auto in = std::ifstream{path, std::ios::binary};
    if (!in)
    {
        return std::nullopt;
    }
    auto bytes = std::array<std::uint8_t, sConfigSize>{};
    in.read(reinterpret_cast<char*>(bytes.data()), bytes.size());
    if (in.gcount() != sConfigSize)
    {
        Logging::LogWarn("Preferences") << "Ignoring short " << path << "\n";
        return std::nullopt;
    }
    return Decode(bytes);
}

Preferences LoadPreferences()
{
    if (auto prefs = LoadFromOwnFile())
    {
        return *prefs;
    }
    return Preferences::Defaults();
}

std::function<void(const Preferences&)>& Listener()
{
    static std::function<void(const Preferences&)> listener{};
    return listener;
}

Preferences& CurrentPreferences()
{
    static Preferences prefs = LoadPreferences();
    return prefs;
}

}

Preferences Preferences::Defaults()
{
    return Preferences{};
}

const Preferences& GetPreferences()
{
    return CurrentPreferences();
}

void InitExtraPreferences(bool mouselook, bool physicalAtmosphere)
{
    CurrentPreferences().mMouselook = mouselook;
    CurrentPreferences().mPhysicalAtmosphere = physicalAtmosphere;
}

void SetPreferencesChangedListener(std::function<void(const Preferences&)>&& listener)
{
    Listener() = std::move(listener);
}

float GetMoveFactor(StepTurnSize size)
{
    switch (size)
    {
    case StepTurnSize::Small:  return 0.6f;
    case StepTurnSize::Medium: return 1.0f;
    case StepTurnSize::Large:  return 1.5f;
    }
    return 1.0f;
}

float GetTurnFactor(StepTurnSize size)
{
    return GetMoveFactor(size);
}

float GetDrawDistanceFactor(Detail detail)
{
    switch (detail)
    {
    case Detail::Minimum: return 0.25f;
    case Detail::Low:     return 0.5f;
    case Detail::High:    return 0.75f;
    case Detail::Maximum: return 1.0f;
    }
    return 1.0f;
}

void SetPreferences(const Preferences& prefs)
{
    CurrentPreferences() = prefs;
    if (Listener())
    {
        Listener()(prefs);
    }

    const auto path = GetConfigPath();
    // The BaK directory may not exist yet, e.g. when the game data
    // is found elsewhere
    auto ec = std::error_code{};
    std::filesystem::create_directories(path.parent_path(), ec);
    if (ec)
    {
        Logging::LogError("Preferences") << "Could not create "
            << path.parent_path() << ": " << ec.message() << "\n";
        return;
    }

    auto out = std::ofstream{path, std::ios::binary | std::ios::trunc};
    if (!out)
    {
        Logging::LogError("Preferences") << "Could not write " << path << "\n";
        return;
    }
    const auto bytes = Encode(prefs);
    out.write(reinterpret_cast<const char*>(bytes.data()), bytes.size());
}

}
