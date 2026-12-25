#pragma once

#include <cstdint>

namespace reality::renderer
{

// Where the color that the rays see is in the block of a material, in 32 bits. A ray may hit any material, and the
// EvaluateMaterial of each one is in its own pixel shader, so rays evaluate the same formula for all of them:
//
//   color = factor * color of the vertices * texture      rgb: the base color. a: the opacity, for alphaCutoff
//
//   0-15   byte offset, from the start of the block, of the factor, a float4
//   16-31  the one of the MaterialTextureReference
//
// 0, which is the header, means that there is none, and it counts as 1. They are offsets and not values, so instances and
// MaterialLibrary::ChangeParameter need nothing else. From core::MaterialShaderDesc::m_rayColorFactor and
// m_rayColorTexture. Read by LoadRaySurface of Shaders/RayTracing/RayScene.hlsli.
struct MaterialRayColor
{
    static constexpr std::uint32_t kOffsetBits = 16;
    static constexpr std::uint32_t kMaxOffset = (1u << kOffsetBits) - 1;

    std::uint32_t value = 0;

    // At most kMaxOffset, or 0.
    static constexpr MaterialRayColor Make(std::uint32_t factorOffset, std::uint32_t textureOffset) noexcept
    {
        return {factorOffset | (textureOffset << kOffsetBits)};
    }
};

static_assert(sizeof(MaterialRayColor) == 4);

} // namespace reality::renderer
