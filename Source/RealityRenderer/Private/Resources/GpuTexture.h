#pragma once

#include <RealityRHI/Bindless/BindlessTextureIndex.h>

#include <nvrhi/nvrhi.h>

#include <cstdint>

namespace reality::renderer
{

// A cooked texture on the GPU. See TextureResources.
struct GpuTexture
{
    nvrhi::TextureHandle texture; // Always in the ShaderResource state.
    rhi::BindlessTextureIndex index = rhi::BindlessTextureIndex::Invalid; // With the dimension of the texture.
    std::uint64_t serial = 0; // Never repeated, unlike the index: tells whether it is still the same one. Not 0.
};

} // namespace reality::renderer
