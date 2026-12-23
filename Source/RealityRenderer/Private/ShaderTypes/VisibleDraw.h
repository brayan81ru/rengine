#pragma once

#include <cstdint>

namespace reality::renderer
{

// A submesh of an instance to draw: VisibleDraw of Shaders/Scene/Draw.hlsli, an element of a structured buffer. The
// vertex shader reads the one of SV_InstanceID, which in SPIR-V already includes the first instance of the command: it
// needs no DrawIndex, which MoltenVK 1.4.1 does not have.
struct VisibleDraw
{
    std::uint32_t instance = 0; // Of GpuInstanceData.
    std::uint32_t material = 0; // MaterialInstance::block.
    std::uint32_t lod = 0; // Of GpuLodData.
};

static_assert(sizeof(VisibleDraw) == 12);

} // namespace reality::renderer
