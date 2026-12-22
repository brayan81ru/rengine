#pragma once

#include <Texture/BlockTexels.h>

#include <cstddef>
#include <cstdint>

namespace reality::cooker
{

// The 8 byte color block of BC1, also the color of BC2 and BC3.
// Source: https://learn.microsoft.com/en-us/windows/win32/direct3d10/d3d10-graphics-programming-guide-resources-block-compression
class Bc1Encoder
{
public:
    // punchThrough (BC1 only): texels with alpha below 128 become transparent black.
    static void Encode(const BlockTexels& texels, bool punchThrough, std::uint32_t refinePasses,
                       std::byte* block) noexcept;
};

} // namespace reality::cooker
