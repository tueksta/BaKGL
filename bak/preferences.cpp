#include "bak/preferences.hpp"

#include "bak/file/fileBuffer.hpp"
#include "bak/fileBufferFactory.hpp"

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

// BaKGL keeps its own copy in the BaK directory, so the original
// game files are never modified.
std::filesystem::path GetConfigPath()
{
    return Paths::Get().GetBakDirectoryPath() / sConfigFile;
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

std::optional<Preferences> LoadFromGameData()
{
    auto& factory = FileBufferFactory::Get();
    if (!factory.DataBufferExists(sConfigFile))
    {
        return std::nullopt;
    }
    auto fb = factory.CreateDataBuffer(sConfigFile);
    if (fb.GetSize() < sConfigSize)
    {
        return std::nullopt;
    }
    auto bytes = std::array<std::uint8_t, sConfigSize>{};
    for (auto& b : bytes)
    {
        b = fb.GetUint8();
    }
    return Decode(bytes);
}

Preferences LoadPreferences()
{
    if (auto prefs = LoadFromOwnFile())
    {
        return *prefs;
    }
    // Fall back to the original game's settings, if they came with the data files
    if (auto prefs = LoadFromGameData())
    {
        return *prefs;
    }
    return Preferences::Defaults();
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

void SetPreferences(const Preferences& prefs)
{
    CurrentPreferences() = prefs;

    const auto path = GetConfigPath();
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
