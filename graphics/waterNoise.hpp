#pragma once

#include <cstdint>
#include <vector>

namespace Graphics {

// The water shaders' noise as a texture, so each value is one lookup
// instead of being worked out: value noise on a square lattice of `cells`
// cells across `size` texels, repeating seamlessly. RGBA8: R the value
// (0 to 1), G and B its slope along x and y per lattice cell, stored as
// slope / sWaterNoiseSlopeRange * 0.5 + 0.5. Row by row from (0, 0).
inline constexpr float sWaterNoiseSlopeRange = 2.0f;
std::vector<std::uint8_t> WaterNoiseTexels(unsigned size, unsigned cells, unsigned seed = 7);

}
