#pragma once

#include <Texture/BlockTexels.h>

#include <cstddef>
#include <cstdint>

namespace reality::cooker
{

// BC7 with its one subset modes: 6 (RGBA 7.7.7.7 and a parity bit, 4 bit indices) and, for blocks
// with varying alpha, 5 (color and alpha with their own 2 bit indices). The partitioned modes, better
// where a block has unrelated colors, are not used yet.
// Source: https://learn.microsoft.com/en-us/windows/win32/direct3d11/bc7-format-mode-reference
class Bc7Encoder
{
public:
    static void Encode(const BlockTexels& texels, std::uint32_t refinePasses, std::byte* block) noexcept;
};

} // namespace reality::cooker
