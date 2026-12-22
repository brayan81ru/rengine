#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace reality::cooker
{

// EndpointSearch description of a BC1 color block: RGB 5:6:5 endpoints and four colors, or three
// plus transparent black.
struct Bc1Codec
{
    static constexpr std::size_t kChannels = 3;
    static constexpr std::size_t kEntries = 4;
    static constexpr std::int32_t kDenominator = 6; // Thirds for four colors, halves for three.
    static constexpr std::array<std::int32_t, 4> kWeights = {0, 6, 2, 4};

    bool threeColors = false; // Then entry 2 is the middle one and entry 3 is not used.

    std::int32_t MaxCode(std::size_t channel) const noexcept { return channel == 1 ? 63 : 31; }

    std::int32_t Quantize(std::int32_t value, std::size_t, std::size_t channel) const noexcept
    {
        const std::int32_t clamped = value > 255 ? 255 : value;
        return (clamped * MaxCode(channel) + 127) / 255;
    }

    static std::int32_t Expand(std::int32_t code, std::size_t channel) noexcept
    {
        return channel == 1 ? (code << 2) | (code >> 4) : (code << 3) | (code >> 2);
    }

    template <class Codes, class Entries>
    void Palette(const Codes& codes, Entries& entries) const noexcept
    {
        for (std::size_t c = 0; c < 3; ++c)
        {
            const std::int32_t low = Expand(codes[0][c], c);
            const std::int32_t high = Expand(codes[1][c], c);
            entries[0][c] = low;
            entries[1][c] = high;
            entries[2][c] = threeColors ? (low + high + 1) / 2 : (2 * low + high + 1) / 3;
            entries[3][c] = threeColors ? entries[2][c] : (low + 2 * high + 1) / 3;
        }
    }
};

} // namespace reality::cooker
