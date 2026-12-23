#pragma once

#include <cstdint>

namespace reality::renderer
{

// DrawListConstants of Shaders/Scene/Draw.hlsli, push constants of everything that IndirectMeshPass draws. See
// ViewConstants.
struct DrawListConstants
{
    std::uint32_t bucket = 0; // DrawBatchKey::GetBucket. Only the mesh shader uses it, to find its clusters.
};

} // namespace reality::renderer
