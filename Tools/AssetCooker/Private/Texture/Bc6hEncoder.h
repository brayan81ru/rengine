#pragma once

#include <Texture/BlockTexels.h>

#include <cstddef>
#include <cstdint>

namespace reality::cooker
{

// BC6H unsigned with its one region mode of 10 bit endpoints (mode 11 of the reference).
// Source: https://learn.microsoft.com/en-us/windows/win32/direct3d11/bc6h-format
class Bc6hEncoder
{
public:
    // texels: bits of non negative half floats, at most 0x7BFF. Alpha is ignored.
    static void Encode(const BlockTexels& texels, std::uint32_t refinePasses, std::byte* block) noexcept;
};

} // namespace reality::cooker
