#include <Texture/Bc6hEncoder.h>

#include <Texture/BlockBits.h>
#include <Texture/BptcWeights.h>
#include <Texture/EndpointSearch.h>

#include <algorithm>
#include <array>
#include <utility>

namespace reality::cooker
{

namespace
{

// The decoder interpolates in a 16 bit space and then scales by 31/64 to get the half. The search
// works in that space too, which is close to logarithmic in the value.
struct Bc6hCodec
{
    static constexpr std::size_t kChannels = 3;
    static constexpr std::size_t kEntries = 16;
    static constexpr std::int32_t kDenominator = 64;
    static constexpr std::array<std::int32_t, 16> kWeights = BptcWeights::kFourBits;

    std::int32_t MaxCode(std::size_t) const noexcept { return 1023; }

    static std::int32_t Unquantize(std::int32_t code) noexcept
    {
        if (code == 0)
        {
            return 0;
        }
        return code == 1023 ? 0xFFFF : ((code << 16) + 0x8000) >> 10;
    }

    std::int32_t Quantize(std::int32_t value, std::size_t, std::size_t) const noexcept
    {
        return std::min(std::max(value, 0) >> 6, 1023);
    }

    template <class Codes, class Entries>
    void Palette(const Codes& codes, Entries& entries) const noexcept
    {
        for (std::size_t c = 0; c < 3; ++c)
        {
            const std::int32_t low = Unquantize(codes[0][c]);
            const std::int32_t high = Unquantize(codes[1][c]);
            for (std::size_t i = 0; i < kEntries; ++i)
            {
                entries[i][c] = ((64 - kWeights[i]) * low + kWeights[i] * high + 32) >> 6;
            }
        }
    }
};

} // namespace

void Bc6hEncoder::Encode(const BlockTexels& texels, std::uint32_t refinePasses, std::byte* block) noexcept
{
    BlockTexels expanded{};
    for (std::size_t i = 0; i < 16; ++i)
    {
        for (std::size_t c = 0; c < 3; ++c)
        {
            expanded[i][c] = (texels[i][c] * 64 + 30) / 31; // Inverse of the final scale.
        }
    }
    const Bc6hCodec codec;
    auto result = EndpointSearch<Bc6hCodec>(codec, expanded, 0, 0xFFFF).Run(refinePasses);
    if (result.indices[0] > 7) // The first index has three bits.
    {
        std::swap(result.codes[0], result.codes[1]);
        for (std::uint8_t& index : result.indices)
        {
            index = static_cast<std::uint8_t>(15 - index);
        }
    }
    BlockBits bits(block);
    bits.Write(0x03, 5); // Mode 11.
    for (const auto& endpoint : result.codes)
    {
        for (const std::int32_t code : endpoint)
        {
            bits.Write(static_cast<std::uint32_t>(code), 10);
        }
    }
    for (std::size_t i = 0; i < 16; ++i)
    {
        bits.Write(result.indices[i], i == 0 ? 3 : 4);
    }
}

} // namespace reality::cooker
