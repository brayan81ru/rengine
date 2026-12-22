#pragma once

#include <cstdint>

namespace reality::renderer
{

// Textures of Core_PBR. The values give their place in MaterialData::samplers, also in HLSL.
enum class MaterialTextureSlot : std::uint32_t
{
    BaseColor = 0,
    MetallicRoughness = 1,
    Normal = 2,
    Occlusion = 3,
    Emissive = 4,
    Count
};

} // namespace reality::renderer
