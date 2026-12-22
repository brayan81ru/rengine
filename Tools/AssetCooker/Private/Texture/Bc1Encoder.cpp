#include <Texture/Bc1Encoder.h>

#include <Texture/Bc1Codec.h>
#include <Texture/BlockBits.h>
#include <Texture/EndpointSearch.h>

#include <utility>

namespace reality::cooker
{

void Bc1Encoder::Encode(const BlockTexels& texels, bool punchThrough, std::uint32_t refinePasses,
                        std::byte* block) noexcept
{
    std::uint32_t opaque = 0xFFFF;
    if (punchThrough)
    {
        for (std::size_t i = 0; i < 16; ++i)
        {
            if (texels[i][3] < 128)
            {
                opaque &= ~(1u << i);
            }
        }
    }
    BlockBits bits(block);
    if (opaque == 0)
    {
        bits.Write(0, 32); // Equal endpoints: three colors and transparent.
        bits.Write(0xFFFFFFFFu, 32);
        return;
    }

    Bc1Codec codec;
    codec.threeColors = opaque != 0xFFFF;
    const EndpointSearch<Bc1Codec> search(codec, texels, 0, opaque);
    auto result = search.Run(refinePasses);

    const auto pack = [](const auto& color) {
        return static_cast<std::uint32_t>(color[0] << 11 | color[1] << 5 | color[2]);
    };
    std::uint32_t color0 = pack(result.codes[0]);
    std::uint32_t color1 = pack(result.codes[1]);
    // The order of the two colors selects the mode: color0 > color1 for four.
    if (color0 == color1 && !codec.threeColors)
    {
        result.indices.fill(0); // Index 0 is color0 in both modes.
    }
    else if (codec.threeColors ? color0 > color1 : color0 < color1)
    {
        std::swap(color0, color1);
        for (std::uint8_t& index : result.indices)
        {
            if (!codec.threeColors || index < 2)
            {
                index ^= 1u;
            }
        }
    }
    bits.Write(color0, 16);
    bits.Write(color1, 16);
    for (std::size_t i = 0; i < 16; ++i)
    {
        bits.Write((opaque >> i & 1u) != 0 ? result.indices[i] : 3u, 2);
    }
}

} // namespace reality::cooker
