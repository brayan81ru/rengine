#pragma once

#include "ShaderTypes/MaterialRayColor.h"

#include <RealityCore/Material/MaterialLayout.h>

#include <cstdint>

namespace reality::renderer
{

// The start of the block of every material, whatever its shader: what the passes need without knowing the parameters.
// MaterialBlockHeader of Shaders/Scene/Material.hlsli, read from a ByteAddressBuffer. See core::MaterialLayout.
struct MaterialBlockHeader
{
    static constexpr std::uint32_t kFlagMasked = 1u << 0; // Discards where opacity < alphaCutoff.
    static constexpr std::uint32_t kFlagTwoSided = 1u << 1; // The normal is flipped in back faces.
    // Discards where opacity is below the noise of the pixel (Ticket 8.4). Never with kFlagMasked. Its pipelines are
    // those of masked materials: which of the two it is, only the shader reads.
    static constexpr std::uint32_t kFlagDithered = 1u << 2;

    std::uint32_t flags = 0;
    float alphaCutoff = 0.5f;
    std::uint32_t shadingModel = 0; // MaterialPrograms::GetShadingModel, for the alpha of GBuffer::surface.
    MaterialRayColor rayColor; // What the rays see of the material.
};

static_assert(sizeof(MaterialBlockHeader) == core::MaterialLayout::kHeaderSize);

} // namespace reality::renderer
