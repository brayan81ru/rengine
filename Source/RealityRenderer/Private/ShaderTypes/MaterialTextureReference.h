#pragma once

#include "Resources/MaterialSamplers.h"

#include <RealityRHI/Bindless/BindlessTextureIndex.h>

#include <cstdint>

namespace reality::renderer
{

// A texture in the block of a material and how to sample it, in 32 bits. SampleMaterialTexture of
// Shaders/Scene/SceneBindings.hlsli unpacks it:
//
//   0-25   rhi::BindlessTextureIndex. 0: there is none, and sampling gives the default value of the description
//   26-30  index of MaterialSamplers
//   31     1 for the second set of texture coordinates
struct MaterialTextureReference
{
    static constexpr std::uint32_t kIndexBits = 26;
    static constexpr std::uint32_t kSamplerBits = 5;
    static constexpr std::uint32_t kTexCoordSetShift = kIndexBits + kSamplerBits;
    static constexpr std::uint32_t kMaxIndex = (1u << kIndexBits) - 1; // r.Bindless.MaxTextures must not exceed it.

    std::uint32_t value = 0;

    // index: at most kMaxIndex. samplerIndex: MaterialSamplers::GetIndex. texCoordSet: 0 or 1.
    static constexpr MaterialTextureReference Make(rhi::BindlessTextureIndex index, std::uint32_t samplerIndex,
                                                   std::uint32_t texCoordSet) noexcept
    {
        return {static_cast<std::uint32_t>(index) | (samplerIndex << kIndexBits) | (texCoordSet << kTexCoordSetShift)};
    }
};

static_assert(sizeof(MaterialTextureReference) == 4);
static_assert(MaterialTextureReference::kTexCoordSetShift == 31);
static_assert(MaterialSamplers::kIndexCount <= (1u << MaterialTextureReference::kSamplerBits));

} // namespace reality::renderer
