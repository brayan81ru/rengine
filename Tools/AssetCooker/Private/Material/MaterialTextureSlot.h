#pragma once

#include <cstdint>

namespace reality::cooker
{

// What a source material uses a texture for.
enum class MaterialTextureSlot : std::uint8_t
{
    BaseColor,
    MetallicRoughness,
    Normal,
    Bump, // The map_bump of an OBJ: a normal map, or a height map, which is not cooked.
    Occlusion,
    Emissive,
};

} // namespace reality::cooker
