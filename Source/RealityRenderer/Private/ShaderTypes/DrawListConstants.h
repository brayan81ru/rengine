#pragma once

#include <cstdint>

namespace reality::renderer
{

// DrawListConstants of Shaders/Scene/Draw.hlsli, push constants of everything that IndirectMeshPass draws. See
// ViewConstants. It replaces DrawConstants, which is gone after the Ticket 7.1.
struct DrawListConstants
{
    std::uint32_t bucket = 0; // MeshPipelineVariant::ToIndex. Only the mesh shader uses it, to find its clusters.
};

} // namespace reality::renderer
