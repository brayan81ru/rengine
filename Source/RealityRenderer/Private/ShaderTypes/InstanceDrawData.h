#pragma once

#include <cstdint>

namespace reality::renderer
{

// How a submesh of an instance is drawn: InstanceDrawData of Shaders/Scene/Instance.hlsli, an element of a structured
// buffer. An instance has one for each submesh of each LOD of its mesh, in the order of the file:
//   GpuInstanceData::firstDraw + GpuLodData::firstSubmesh + submesh
// Clusters use those of LOD 0.
struct InstanceDrawData
{
    static constexpr std::uint32_t kNotOpaque = 0xFFFFFFFF; // Its material blends: only ForwardPass draws it.

    std::uint32_t material = 0; // Of MaterialData.
    std::uint32_t batch = kNotOpaque; // Of DrawBatches.
    std::uint32_t bucket = kNotOpaque; // MeshPipelineVariant::ToIndex.
};

static_assert(sizeof(InstanceDrawData) == 12);

} // namespace reality::renderer
