#pragma once

#include <cstdint>

namespace reality::rendercore
{

enum class RdgResourceType : std::uint8_t
{
    Texture,
    Buffer,
    AccelStruct // Always imported. It has a single subresource, as buffers.
};

} // namespace reality::rendercore
