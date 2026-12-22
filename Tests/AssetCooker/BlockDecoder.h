#pragma once

#include <RealityCore/Formats/DxgiFormat.h>

#include <array>
#include <cstdint>

// Test-side decoder of the blocks, written from the format reference and not from the encoders. Of
// BC6H and BC7 it knows only the modes that the cooker writes; other modes give -1 in every value.
class BlockDecoder
{
public:
    using Texels = std::array<std::array<std::int32_t, 4>, 16>;

    static Texels Decode(const std::uint8_t* block, reality::core::DxgiFormat format);
};
