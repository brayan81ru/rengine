#pragma once

#include <cstdint>

namespace reality::rhi
{

// Position of a texture in BindlessTables. Shaders receive its value as a uint.
enum class BindlessTextureIndex : std::uint32_t
{
    // Never holds a texture, so data filled with zeros means "no texture". Shaders must not read it:
    // compare with BINDLESS_INVALID_INDEX.
    Invalid = 0
};

} // namespace reality::rhi
