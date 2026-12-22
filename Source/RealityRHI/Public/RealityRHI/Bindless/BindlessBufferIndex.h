#pragma once

#include <cstdint>

namespace reality::rhi
{

// Position of a buffer in BindlessTables. Shaders receive its value as a uint.
enum class BindlessBufferIndex : std::uint32_t
{
    // Never holds a buffer, so data filled with zeros means "no buffer". Shaders must not read it:
    // compare with BINDLESS_INVALID_INDEX.
    Invalid = 0
};

} // namespace reality::rhi
