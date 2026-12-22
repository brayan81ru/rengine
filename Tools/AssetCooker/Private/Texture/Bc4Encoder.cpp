#include <Texture/Bc4Encoder.h>

#include <Texture/BlockBits.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <limits>

namespace reality::cooker
{

namespace
{

// How far from the extremes of the block the endpoints are tried.
constexpr std::int32_t kSearchRadius = 3;

struct Candidate
{
    std::int32_t end0 = 0;
    std::int32_t end1 = 0;
    std::array<std::uint8_t, 16> indices{};
    std::int64_t error = std::numeric_limits<std::int64_t>::max();
};

void Try(const BlockTexels& texels, std::size_t channel, std::int32_t end0, std::int32_t end1, Candidate& best) noexcept
{
    std::array<std::int32_t, 8> palette{end0, end1};
    if (end0 > end1) // Six interpolated values.
    {
        for (std::int32_t i = 1; i < 7; ++i)
        {
            palette[static_cast<std::size_t>(i) + 1] = ((7 - i) * end0 + i * end1 + 3) / 7;
        }
    }
    else // Four, plus 0 and 255.
    {
        for (std::int32_t i = 1; i < 5; ++i)
        {
            palette[static_cast<std::size_t>(i) + 1] = ((5 - i) * end0 + i * end1 + 2) / 5;
        }
        palette[6] = 0;
        palette[7] = 255;
    }
    Candidate candidate{end0, end1, {}, 0};
    for (std::size_t t = 0; t < 16 && candidate.error < best.error; ++t)
    {
        std::int32_t bestDistance = std::numeric_limits<std::int32_t>::max();
        for (std::size_t i = 0; i < palette.size(); ++i)
        {
            const std::int32_t distance = std::abs(texels[t][channel] - palette[i]);
            if (distance < bestDistance)
            {
                bestDistance = distance;
                candidate.indices[t] = static_cast<std::uint8_t>(i);
            }
        }
        candidate.error += std::int64_t{bestDistance} * bestDistance;
    }
    if (candidate.error < best.error)
    {
        best = candidate;
    }
}

} // namespace

void Bc4Encoder::Encode(const BlockTexels& texels, std::size_t channel, std::byte* block) noexcept
{
    std::int32_t low = 255;
    std::int32_t high = 0;
    std::int32_t innerLow = 255; // Without the 0 and 255 that the second mode has for free.
    std::int32_t innerHigh = 0;
    for (const auto& texel : texels)
    {
        const std::int32_t value = texel[channel];
        low = std::min(low, value);
        high = std::max(high, value);
        if (value != 0 && value != 255)
        {
            innerLow = std::min(innerLow, value);
            innerHigh = std::max(innerHigh, value);
        }
    }

    Candidate best;
    Try(texels, channel, high, low, best);
    Try(texels, channel, std::min(innerLow, innerHigh), innerHigh, best);
    for (std::int32_t a = -kSearchRadius; a <= kSearchRadius && best.error != 0; ++a)
    {
        for (std::int32_t b = -kSearchRadius; b <= kSearchRadius; ++b)
        {
            Try(texels, channel, std::clamp(high + a, 0, 255), std::clamp(low + b, 0, 255), best);
        }
    }

    BlockBits bits(block);
    bits.Write(static_cast<std::uint32_t>(best.end0), 8);
    bits.Write(static_cast<std::uint32_t>(best.end1), 8);
    for (const std::uint8_t index : best.indices)
    {
        bits.Write(index, 3);
    }
}

} // namespace reality::cooker
