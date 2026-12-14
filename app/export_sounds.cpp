// Lists the variants of game sounds and saves each one as a file:
// MIDI variants as .mid, sampled variants as .wav.
//
// Usage: export_sounds <output folder> [sound numbers...]
// Run from the folder with the game data (frp.sx). Without numbers, all
// sounds are listed and saved. The files are made from game data: not
// for distribution.

#include "bak/file/fileBuffer.hpp"
#include "bak/soundStore.hpp"

#include "com/logger.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace {

void ExportSound(unsigned id, const std::filesystem::path& folder)
{
    auto& data = BAK::SoundStore::Get().GetSoundData(id);
    std::cout << id << " " << data.GetName() << " (type " << data.GetType()
        << "): " << data.GetSounds().size() << " variant(s)\n";

    unsigned variant = 0;
    for (auto& sound : data.GetSounds())
    {
        const auto format = sound.GetFormat();
        const auto* extension = format == BAK::SoundFormat::Wave ? ".wav"
            : format == BAK::SoundFormat::Midi ? ".mid" : ".bin";
        auto* samples = sound.GetSamples();
        const auto size = samples ? samples->GetSize() : 0;
        std::cout << "  variant " << variant << ": device code " << sound.GetType()
            << ", " << (format == BAK::SoundFormat::Wave ? "sampled"
                : format == BAK::SoundFormat::Midi ? "MIDI" : "unknown")
            << ", " << size << " bytes\n";

        if (samples && size > 0)
        {
            const auto name = std::to_string(id) + "_" + data.GetName()
                + "_v" + std::to_string(variant)
                + "_dev" + std::to_string(sound.GetType()) + extension;
            samples->Seek(0);
            std::ofstream out{folder / name, std::ios::binary};
            out.write(reinterpret_cast<const char*>(samples->GetCurrent()), size);
        }
        variant++;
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
