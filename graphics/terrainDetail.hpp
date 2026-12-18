#pragma once

#include "graphics/meshObject.hpp"

namespace Graphics {

// The marker of a face drawn with the terrain material (its texture blend):
// its texture coordinates are then its place in the model, in metres, as
// (x, z, -1 - y)
constexpr float sTerrainMaterial = -1.0f;

// A hill or mountain made finer: its faces cut into cells of a few metres,
// raised and lowered with noise in the model's own space (its foot stays
// where it is, so it still meets the ground), with normals and colours
// smoothed across its faces, and marked for the terrain material. Textured
// faces of the kept layers (water, a waterfall, its bank) stay as they are,
// and the rock around them as the original has it, so they still meet.
// scale: the model's scale (metres per model unit).
MeshObject DetailHill(
    const MeshObject& mesh,
    float scale,
    const std::vector<float>& keptLayers);

// Noise in [-1, 1], smooth, from a position (any units; a cell per unit)
float HillNoise(glm::vec3 p);

}
