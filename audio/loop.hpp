#pragma once

#include <cstdint>
#include <vector>

namespace AudioA {

// Makes interleaved samples loop without a click: the last fadeFrames
// frames are blended into the first ones (fading in over fading out) and
// then dropped, so the end runs straight on into the start. Leaves
// samples shorter than two fades as they are.
template <typename Sample>
void CrossfadeLoop(std::vector<Sample>& samples, unsigned channels, std::size_t fadeFrames);

// A waterfall's roar: deep rumbling noise with a hiss on top, a little
// different in each ear, as 16 bit interleaved stereo that loops without
// a click. seconds long at rate samples a second.
std::vector<std::int16_t> WaterfallRoar(unsigned rate, float seconds, unsigned seed = 1);

// The left and right gains (0 to 255, as Mix_SetPanning takes them) for a
// sound pan from -1 (left) to 1 (right): full on the near side, fading on
// the far one but never silent
std::pair<std::uint8_t, std::uint8_t> PanGains(float pan);

}
