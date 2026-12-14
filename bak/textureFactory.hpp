#pragma once

#include <string_view>
#include <vector>

#include <string>

namespace Graphics {
class Texture;
class TextureStore;
}

namespace BAK {

class Image;
class Palette;

// Load a PNG as a texture that is drawn at targetWidth x targetHeight,
// whatever its actual resolution (used for higher resolution replacements)
Graphics::Texture PNGToTexture(std::string path, unsigned targetWidth, unsigned targetHeight);

class TextureFactory
{
public:
    static Graphics::TextureStore MakeTextureStore(
        std::string_view bmx,
        std::string_view pal);

    static void AddToTextureStore(
        Graphics::TextureStore&,
        std::string_view bmx,
        std::string_view pal);

    static void AddScreenToTextureStore(
        Graphics::TextureStore&,
        std::string_view scx,
        std::string_view pal);

    static void AddTerrainToTextureStore(
        Graphics::TextureStore&,
        const Image& terrain,
        const Palette&);

    static void AddToTextureStore(
        Graphics::TextureStore& store,
        const Image& image,
        const Palette& palette);

    static void AddToTextureStore(
        Graphics::TextureStore& store,
        const std::vector<Image>& images,
        const Palette& palette);
};

}
