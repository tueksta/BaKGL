// Lists the flat pictures (sprites) placed in the 3D world of every zone:
// trees, bushes, people and the like, with how often each is placed and
// its size in the world, and writes each picture as a PNG.
//
//   cd <data folder> && list_sprites <output folder>
//
// Prints CSV: zone, name, sprite index, entity type, picture size (pixels),
// size in the world (game units: width, height), placements in the zone.
// The PNGs are made from the game's data: for reference only, not for
// distribution.

#include "bak/encounter/encounter.hpp"
#include "bak/resourceNames.hpp"
#include "bak/worldFactory.hpp"

#include "com/logger.hpp"
#include "com/png.hpp"

#include <algorithm>
#include <filesystem>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>

namespace {

void WriteTexture(const std::filesystem::path& path, Graphics::Texture texture)
{
    // Textures are kept upside down for OpenGL
    texture.Invert();
    auto image = PNGImage{texture.GetWidth(), texture.GetHeight(), {}};
    const auto& pixels = texture.GetTexture();
    image.mPixels.reserve(pixels.size());
    const auto toByte = [](float v){
        return static_cast<std::uint8_t>(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f);
    };
    for (const auto& p : pixels)
        image.mPixels.push_back(PNGColor{toByte(p.r), toByte(p.g), toByte(p.b), toByte(p.a)});
    WritePNG(path.string().c_str(), image);
}

}

int ListSprites(int argc, char** argv);

int main(int argc, char** argv)
{
    try
    {
        return ListSprites(argc, argv);
    }
    catch (const std::runtime_error* e)
    {
        // (BaKGL throws pointers when a data file is missing)
        std::cerr << "Error: " << e->what()
            << "Run list_sprites in the folder with krondor.rmf and krondor.001.\n";
    }
    catch (const std::exception& e)
    {
        std::cerr << "Error: " << e.what() << "\n";
    }
    return 1;
}

int ListSprites(int argc, char** argv)
{
    if (argc != 2)
    {
        std::cerr << "Usage: list_sprites <output folder>  (run in the game data folder)\n";
        return 1;
    }
    Logging::LogState::SetLevel(Logging::LogLevel::Fatal);

    const auto output = std::filesystem::path{argv[1]};
    std::filesystem::create_directories(output);

    std::cout << "zone,name,sprite,entityType,pixelsW,pixelsH,worldW,worldH,placed\n";
    for (unsigned zone = 1; zone <= 12; ++zone)
    {
        const auto label = BAK::ZoneLabel{zone};
        const auto textures = BAK::ZoneTextureStore{label};
        const auto items = BAK::ZoneItemStore{label, textures};
        const auto tiles = BAK::WorldTileStore{items, BAK::Encounter::EncounterFactory{}};

        auto placed = std::map<std::string, unsigned>{};
        for (const auto& tile : tiles.GetTiles())
            for (const auto& instance : tile.GetItems())
                ++placed[instance.GetZoneItem().GetName()];

        for (const auto& item : items.GetItems())
        {
            if (!item.IsSprite()) continue;
            const auto sprite = item.GetColors().at(0);
            const auto& texture = textures.GetTexture(sprite);
            const auto& v = item.GetVertices();
            const auto worldW = v.size() == 4 ? v[1].x - v[0].x : 0;
            const auto worldH = v.size() == 4 ? v[0].y : 0;
            const auto count = placed.contains(item.GetName()) ? placed[item.GetName()] : 0u;
            std::cout << zone << "," << item.GetName() << "," << +sprite << ","
                << static_cast<unsigned>(item.GetEntityType()) << ","
                << texture.GetWidth() << "," << texture.GetHeight() << ","
                << worldW << "," << worldH << "," << count << "\n";

            auto name = std::string{"Z"} + (zone < 10 ? "0" : "") + std::to_string(zone)
                + "_" + item.GetName() + ".png";
            WriteTexture(output / name, texture);
        }
    }
    return 0;
}
