#include "audio/loop.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <random>

namespace AudioA {

template <typename Sample>
void CrossfadeLoop(std::vector<Sample>& samples, unsigned channels, std::size_t fadeFrames)
{
    const auto frames = samples.size() / channels;
    if (fadeFrames == 0 || frames < 2 * fadeFrames) return;
    const auto tail = frames - fadeFrames;
    for (std::size_t f = 0; f < fadeFrames; f++)
    {
        // Equal power, so the noise does not dip in loudness mid fade
        const auto t = (static_cast<double>(f) + 0.5) / static_cast<double>(fadeFrames);
        const auto in = std::sin(t * M_PI / 2.0);
        const auto out = std::cos(t * M_PI / 2.0);
        for (unsigned c = 0; c < channels; c++)
        {
            auto& head = samples[f * channels + c];
            const auto end = samples[(tail + f) * channels + c];
            const auto mixed = in * static_cast<double>(head) + out * static_cast<double>(end);
            if constexpr (std::is_integral_v<Sample>)
                head = static_cast<Sample>(std::clamp(std::lround(mixed),
                    static_cast<long>(std::numeric_limits<Sample>::min()),
                    static_cast<long>(std::numeric_limits<Sample>::max())));
            else
                head = static_cast<Sample>(mixed);
        }
    }
    samples.resize(tail * channels);
}

template void CrossfadeLoop(std::vector<std::int16_t>&, unsigned, std::size_t);
template void CrossfadeLoop(std::vector<float>&, unsigned, std::size_t);

std::vector<std::int16_t> WaterfallRoar(unsigned rate, float seconds, unsigned seed)
{
    const auto fade = static_cast<std::size_t>(rate / 2);
    const auto frames = static_cast<std::size_t>(rate * seconds) + fade;
    std::mt19937 random{seed};
    std::normal_distribution<float> white{0.0f, 1.0f};

    std::vector<float> roar(frames * 2);
    for (unsigned c = 0; c < 2; c++)
    {
        // Brown noise (the rumble, leaky so it does not wander off), pink-ish
        // noise (the body) and a softened hiss (the spray)
        float brown = 0.0f;
        float pink = 0.0f;
        float hiss = 0.0f;
        for (std::size_t f = 0; f < frames; f++)
        {
            const auto w = white(random);
            brown = 0.995f * brown + 0.06f * w;
            pink = 0.9f * pink + 0.1f * w;
            hiss = 0.5f * hiss + 0.5f * w;
            roar[f * 2 + c] = 1.6f * brown + 1.0f * pink + 0.12f * hiss;
        }
    }
    CrossfadeLoop(roar, 2, fade);

    float peak = 0.0f;
    for (const auto s : roar) peak = std::max(peak, std::abs(s));
    const auto scale = peak > 0.0f ? 0.7f * 32767.0f / peak : 0.0f;
    std::vector<std::int16_t> samples(roar.size());
    for (std::size_t i = 0; i < roar.size(); i++)
        samples[i] = static_cast<std::int16_t>(std::lround(roar[i] * scale));
    return samples;
}

std::pair<std::uint8_t, std::uint8_t> PanGains(float pan)
{
    pan = std::clamp(pan, -1.0f, 1.0f);
    const auto Gain = [](float side){
        return static_cast<std::uint8_t>(std::lround(255.0f * (1.0f - 0.6f * std::max(0.0f, side)))); };
    // A sound on the right fades the left ear, and the other way round
    return {Gain(pan), Gain(-pan)};
}

}
