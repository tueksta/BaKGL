// Lists the variants of game sounds with their length and loudness, and
// saves each one: MIDI variants as .mid plus a .wav rendered with ADLMIDI
// (the game's default synthesizer), sampled variants as .wav.
//
// Usage: export_sounds <output folder> [sound numbers...]
// Finds the game data like main3d (config.json here or in ~/bak). Without
// numbers, all sounds are listed and saved. The files are made from game
// data: not for distribution.

#include "app/config.hpp"

#include "bak/file/fileBuffer.hpp"
#include "bak/soundStore.hpp"

#include "com/logger.hpp"
#include "com/path.hpp"

#include <adlmidi.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

namespace {

constexpr unsigned sRate = 44100;

struct Level
{
    double mSeconds;
    double mPeakDb;
    double mRmsDb;
};

double ToDb(double value)
{
    return value > 0 ? 20.0 * std::log10(value) : -120.0;
}

// samples in -1..1, interleaved channels
Level Measure(const std::vector<float>& samples, unsigned channels, unsigned rate)
{
    double peak = 0, sum = 0;
    for (auto s : samples)
    {
        peak = std::max(peak, static_cast<double>(std::abs(s)));
        sum += static_cast<double>(s) * s;
    }
    const auto rms = samples.empty() ? 0.0 : std::sqrt(sum / samples.size());
    return Level{
        static_cast<double>(samples.size()) / channels / rate,
        ToDb(peak), ToDb(rms)};
}

void WriteWav16(const std::filesystem::path& path, const std::vector<std::int16_t>& data,
    unsigned channels, unsigned rate)
{
    std::ofstream out{path, std::ios::binary};
    auto put32 = [&](std::uint32_t v){ out.write(reinterpret_cast<const char*>(&v), 4); };
    auto put16 = [&](std::uint16_t v){ out.write(reinterpret_cast<const char*>(&v), 2); };
    const auto bytes = static_cast<std::uint32_t>(data.size() * 2);
    out.write("RIFF", 4); put32(36 + bytes); out.write("WAVE", 4);
    out.write("fmt ", 4); put32(16); put16(1); put16(channels); put32(rate);
    put32(rate * channels * 2); put16(channels * 2); put16(16);
    out.write("data", 4); put32(bytes);
    out.write(reinterpret_cast<const char*>(data.data()), bytes);
}

// Renders a MIDI file with ADLMIDI, as the game hears it with "ADLMIDI"
std::vector<std::int16_t> RenderMidi(const std::uint8_t* data, unsigned size)
{
    std::vector<std::int16_t> out{};
    auto* player = adl_init(sRate);
    if (!player)
        return out;
    if (adl_openData(player, data, size) == 0)
    {
        adl_setLoopEnabled(player, 0);
        std::vector<short> buffer(4096);
        int count = 0;
        while ((count = adl_play(player, static_cast<int>(buffer.size()), buffer.data())) > 0)
            out.insert(out.end(), buffer.begin(), buffer.begin() + count);
    }
    adl_close(player);
    return out;
}

void PrintLevel(const Level& level)
{
    std::cout << std::fixed << std::setprecision(2) << level.mSeconds << " s, peak "
        << std::setprecision(1) << level.mPeakDb << " dBFS, RMS " << level.mRmsDb << " dBFS";
}

void ExportSound(unsigned id, const std::filesystem::path& folder)
{
    auto& data = BAK::SoundStore::Get().GetSoundData(id);
    std::cout << id << " " << data.GetName() << " (type " << data.GetType()
        << "): " << data.GetSounds().size() << " variant(s)\n";

    unsigned variant = 0;
    for (auto& sound : data.GetSounds())
    {
        const auto base = std::to_string(id) + "_" + data.GetName()
            + "_v" + std::to_string(variant) + "_dev" + std::to_string(sound.GetType());
        auto* samples = sound.GetSamples();
        const auto size = samples ? samples->GetSize() : 0u;
        std::cout << "  variant " << variant << " (device code " << sound.GetType() << "): ";
        variant++;
        if (!samples || size == 0)
        {
            std::cout << "empty\n";
            continue;
        }
        samples->Seek(0);
        const auto* bytes = samples->GetCurrent();

        if (sound.GetFormat() == BAK::SoundFormat::Midi)
        {
            std::ofstream{folder / (base + ".mid"), std::ios::binary}
                .write(reinterpret_cast<const char*>(bytes), size);
            const auto rendered = RenderMidi(bytes, size);
            WriteWav16(folder / (base + "_adlmidi.wav"), rendered, 2, sRate);
            std::vector<float> f(rendered.size());
            std::transform(rendered.begin(), rendered.end(), f.begin(),
                [](auto s){ return s / 32768.0f; });
            std::cout << "MIDI, rendered with ADLMIDI: ";
            PrintLevel(Measure(f, 2, sRate));
        }
        else if (sound.GetFormat() == BAK::SoundFormat::Wave && size > 44)
        {
            std::ofstream{folder / (base + ".wav"), std::ios::binary}
                .write(reinterpret_cast<const char*>(bytes), size);
            // 8 bit unsigned mono PCM after the 44 byte header
            std::uint32_t rate = 0;
            std::copy_n(bytes + 24, 4, reinterpret_cast<std::uint8_t*>(&rate));
            std::vector<float> f{};
            for (unsigned i = 44; i < size; i++)
                f.push_back((bytes[i] - 128) / 128.0f);
            std::cout << "sampled, " << rate << " Hz: ";
            PrintLevel(Measure(f, 1, rate ? rate : 11025));
        }
        else
        {
            std::cout << "unknown format";
        }
        std::cout << "\n";
    }
}

void SetGameDataPath()
{
    const auto home = std::filesystem::path{Paths::Get().GetBakDirectoryPath()};
    for (const auto& path : {std::filesystem::path{"config.json"}, home / "config.json"})
    {
        if (std::filesystem::exists(path))
        {
            const auto config = Config::LoadConfig(path.string());
            if (!config.mPaths.mGameData.empty())
                Paths::Get().SetBakDirectory(config.mPaths.mGameData);
            return;
        }
    }
}

}

int main(int argc, char** argv)
{
    Logging::LogState::SetLevel(Logging::LogLevel::Fatal);

    if (argc < 2)
    {
        std::cerr << "Usage: " << argv[0] << " <output folder> [sound numbers...]\n";
        return 1;
    }

    const auto folder = std::filesystem::path{argv[1]};
    std::filesystem::create_directories(folder);

    std::vector<unsigned> ids{};
    for (int i = 2; i < argc; i++)
        ids.push_back(static_cast<unsigned>(std::stoul(argv[i])));
    if (ids.empty())
        for (unsigned i = 0; i < 1000; i++)
            ids.push_back(i);

    try
    {
        SetGameDataPath();
        BAK::SoundStore::Get();
    }
    catch (const std::runtime_error* error) // the file factory throws pointers
    {
        std::cerr << error->what();
        return 1;
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << "\n";
        return 1;
    }

    for (auto id : ids)
    {
        try
        {
            ExportSound(id, folder);
        }
        catch (const std::out_of_range&)
        {
            if (argc > 2)
                std::cout << id << ": no such sound\n";
        }
    }
    return 0;
}
