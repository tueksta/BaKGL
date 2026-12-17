#include "graphics/waterNoise.hpp"

#include <algorithm>
#include <cmath>
#include <random>

namespace Graphics {

std::vector<std::uint8_t> WaterNoiseTexels(unsigned size, unsigned cells, unsigned seed)
{
    std::mt19937 random{seed};
    std::uniform_real_distribution<float> uniform{0.0f, 1.0f};
    std::vector<float> lattice(cells * cells);
    for (auto& v : lattice) v = uniform(random);
    const auto At = [&](int x, int y){
        const auto wrap = [&](int v){ return ((v % static_cast<int>(cells)) + static_cast<int>(cells)) % static_cast<int>(cells); };
        return lattice[wrap(y) * cells + wrap(x)]; };
    // Smoothstep easing between lattice points, and its slope
    const auto Ease = [](float t){ return t * t * (3.0f - 2.0f * t); };
    const auto EaseSlope = [](float t){ return 6.0f * t * (1.0f - t); };

    std::vector<std::uint8_t> texels(size * size * 4);
    const auto ToByte = [](float v){
        return static_cast<std::uint8_t>(std::lround(std::clamp(v, 0.0f, 1.0f) * 255.0f)); };
    const auto perTexel = static_cast<float>(cells) / static_cast<float>(size);
    for (unsigned j = 0; j < size; j++)
    {
        for (unsigned i = 0; i < size; i++)
        {
            // At the texel's centre, where linear filtering puts it
            const auto x = (static_cast<float>(i) + 0.5f) * perTexel;
            const auto y = (static_cast<float>(j) + 0.5f) * perTexel;
            const auto cx = static_cast<int>(std::floor(x));
            const auto cy = static_cast<int>(std::floor(y));
            const auto fx = x - cx;
            const auto fy = y - cy;
            const auto a = At(cx, cy);
            const auto b = At(cx + 1, cy);
            const auto c = At(cx, cy + 1);
            const auto d = At(cx + 1, cy + 1);
            const auto u = Ease(fx);
            const auto v = Ease(fy);
            const auto value = a + (b - a) * u + (c - a) * v + (a - b - c + d) * u * v;
            const auto slopeX = EaseSlope(fx) * ((b - a) + (a - b - c + d) * v);
            const auto slopeY = EaseSlope(fy) * ((c - a) + (a - b - c + d) * u);
            auto* texel = &texels[(j * size + i) * 4];
            texel[0] = ToByte(value);
            texel[1] = ToByte(slopeX / sWaterNoiseSlopeRange * 0.5f + 0.5f);
            texel[2] = ToByte(slopeY / sWaterNoiseSlopeRange * 0.5f + 0.5f);
            texel[3] = 255;
        }
    }
    return texels;
}

}
