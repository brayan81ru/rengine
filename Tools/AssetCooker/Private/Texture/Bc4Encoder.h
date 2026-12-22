#pragma once

#include <Texture/BlockTexels.h>

#include <cstddef>

namespace reality::cooker
{

// The 8 byte block of one channel: BC4, each half of BC5 and the alpha of BC3.
class Bc4Encoder
{
public:
    static void Encode(const BlockTexels& texels, std::size_t channel, std::byte* block) noexcept;
};

} // namespace reality::cooker
