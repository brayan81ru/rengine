#include <Texture/Bc7Encoder.h>

#include <Texture/BlockBits.h>
#include <Texture/BptcWeights.h>
#include <Texture/EndpointSearch.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <utility>

namespace reality::cooker
{

namespace
{

template <class Codes, class Entries, std::size_t N>
void Interpolate(const Codes& values, const std::array<std::int32_t, N>& weights, Entries& entries) noexcept
{
    for (std::size_t i = 0; i < N; ++i)
    {
        for (std::size_t c = 0; c < values[0].size(); ++c)
        {
            entries[i][c] = ((64 - weights[i]) * values[0][c] + weights[i] * values[1][c] + 32) >> 6;
        }
    }
}

// Mode 6, for given parity bits of the two endpoints.
struct Mode6Codec
{
    static constexpr std::size_t kChannels = 4;
    static constexpr std::size_t kEntries = 16;
    static constexpr std::int32_t kDenominator = 64;
    static constexpr std::array<std::int32_t, 16> kWeights = BptcWeights::kFourBits;

    std::array<std::int32_t, 2> parity{};

    std::int32_t MaxCode(std::size_t) const noexcept { return 127; }

    std::int32_t Quantize(std::int32_t value, std::size_t endpoint, std::size_t) const noexcept
    {
        return std::clamp((value - parity[endpoint] + 1) / 2, 0, 127);
    }

    template <class Codes, class Entries>
    void Palette(const Codes& codes, Entries& entries) const noexcept
    {
        Codes values{};
        for (std::size_t e = 0; e < 2; ++e)
        {
            for (std::size_t c = 0; c < 4; ++c)
            {
                values[e][c] = codes[e][c] << 1 | parity[e];
            }
        }
        Interpolate(values, kWeights, entries);
    }
};

// Color of mode 5: 7 bits, expanded by repeating the high one.
struct Mode5ColorCodec
{
    static constexpr std::size_t kChannels = 3;
    static constexpr std::size_t kEntries = 4;
    static constexpr std::int32_t kDenominator = 64;
    static constexpr std::array<std::int32_t, 4> kWeights = BptcWeights::kTwoBits;

    std::int32_t MaxCode(std::size_t) const noexcept { return 127; }

    std::int32_t Quantize(std::int32_t value, std::size_t, std::size_t) const noexcept
    {
        return (std::min(value, 255) * 127 + 127) / 255;
    }

    template <class Codes, class Entries>
    void Palette(const Codes& codes, Entries& entries) const noexcept
    {
        Codes values{};
        for (std::size_t e = 0; e < 2; ++e)
        {
            for (std::size_t c = 0; c < 3; ++c)
            {
                values[e][c] = codes[e][c] << 1 | codes[e][c] >> 6;
            }
        }
        Interpolate(values, kWeights, entries);
    }
};

// Alpha of mode 5: 8 bits.
struct Mode5AlphaCodec
{
    static constexpr std::size_t kChannels = 1;
    static constexpr std::size_t kEntries = 4;
    static constexpr std::int32_t kDenominator = 64;
    static constexpr std::array<std::int32_t, 4> kWeights = BptcWeights::kTwoBits;

    std::int32_t MaxCode(std::size_t) const noexcept { return 255; }

    std::int32_t Quantize(std::int32_t value, std::size_t, std::size_t) const noexcept
    {
        return std::min(value, 255);
    }

    template <class Codes, class Entries>
    void Palette(const Codes& codes, Entries& entries) const noexcept
    {
        Interpolate(codes, kWeights, entries);
    }
};

// The first index is stored with one bit less, so its high bit must be zero: swap the endpoints.
template <class Result>
void FixAnchor(Result& result, std::uint8_t maxIndex) noexcept
{
    if (result.indices[0] > maxIndex / 2)
    {
        std::swap(result.codes[0], result.codes[1]);
        for (std::uint8_t& index : result.indices)
        {
            index = static_cast<std::uint8_t>(maxIndex - index);
        }
    }
}

} // namespace

void Bc7Encoder::Encode(const BlockTexels& texels, std::uint32_t refinePasses, std::byte* block) noexcept
{
    bool opaque = true;
    bool constantAlpha = true;
    for (const auto& texel : texels)
    {
        opaque = opaque && texel[3] == 255;
        constantAlpha = constantAlpha && texel[3] == texels[0][3];
    }

    Mode6Codec codec;
    EndpointSearch<Mode6Codec>::Result mode6;
    std::array<std::int32_t, 2> parity{};
    // Alpha 255 needs both parity bits set.
    for (std::int32_t combination = opaque ? 3 : 0; combination < 4; ++combination)
    {
        codec.parity = {combination & 1, combination >> 1};
        const auto result = EndpointSearch<Mode6Codec>(codec, texels, 0, 0xFFFF).Run(refinePasses);
        if (result.error < mode6.error)
        {
            mode6 = result;
            parity = codec.parity;
        }
    }

    if (!constantAlpha)
    {
        const Mode5ColorCodec colorCodec;
        const Mode5AlphaCodec alphaCodec;
        auto color = EndpointSearch<Mode5ColorCodec>(colorCodec, texels, 0, 0xFFFF).Run(refinePasses);
        auto alpha = EndpointSearch<Mode5AlphaCodec>(alphaCodec, texels, 3, 0xFFFF).Run(refinePasses);
        if (color.error + alpha.error < mode6.error)
        {
            FixAnchor(color, 3);
            FixAnchor(alpha, 3);
            BlockBits bits(block);
            bits.Write(1u << 5, 6);
            bits.Write(0, 2); // No channel rotation.
            for (std::size_t c = 0; c < 3; ++c)
            {
                bits.Write(static_cast<std::uint32_t>(color.codes[0][c]), 7);
                bits.Write(static_cast<std::uint32_t>(color.codes[1][c]), 7);
            }
            bits.Write(static_cast<std::uint32_t>(alpha.codes[0][0]), 8);
            bits.Write(static_cast<std::uint32_t>(alpha.codes[1][0]), 8);
            for (std::size_t i = 0; i < 16; ++i)
            {
                bits.Write(color.indices[i], i == 0 ? 1 : 2);
            }
            for (std::size_t i = 0; i < 16; ++i)
            {
                bits.Write(alpha.indices[i], i == 0 ? 1 : 2);
            }
            return;
        }
    }

    if (mode6.indices[0] > 7)
    {
        std::swap(parity[0], parity[1]);
    }
    FixAnchor(mode6, 15);
    BlockBits bits(block);
    bits.Write(1u << 6, 7);
    for (std::size_t c = 0; c < 4; ++c)
    {
        bits.Write(static_cast<std::uint32_t>(mode6.codes[0][c]), 7);
        bits.Write(static_cast<std::uint32_t>(mode6.codes[1][c]), 7);
    }
    bits.Write(static_cast<std::uint32_t>(parity[0]), 1);
    bits.Write(static_cast<std::uint32_t>(parity[1]), 1);
    for (std::size_t i = 0; i < 16; ++i)
    {
        bits.Write(mode6.indices[i], i == 0 ? 3 : 4);
    }
}

} // namespace reality::cooker
