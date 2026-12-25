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

    std::uint32_t material = 0; // MaterialInstance::block.
    std::uint32_t batch = kNotOpaque; // Of DrawBatches.
    std::uint32_t bucket = kNotOpaque; // DrawBatchKey::GetBucket.
    std::uint32_t firstIndex = 0; // Of the submesh, in MeshTables::GetIndexBuffer. For the hits of the rays.
};

static_assert(sizeof(InstanceDrawData) == 16);

} // namespace reality::renderer
