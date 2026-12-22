#pragma once

#include <Texture/BlockTexels.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <limits>

namespace reality::cooker
{

// Finds the two endpoints of a block whose interpolation is closest to its texels, with integer
// arithmetic only, so that every platform and compiler picks the same ones.
//
// Codec describes a block mode:
//   kChannels, kEntries (palette size), kDenominator and kWeights[kEntries]: entry i is
//     (kDenominator - kWeights[i]) * low + kWeights[i] * high;
//   int Quantize(int value, int endpoint, int channel): the stored code nearest to a value;
//   int MaxCode(int channel);
//   void Palette(const Codes&, Entries&): the values that a decoder gets.
// The method is the one of squish and of the reference BC compressors: axis of the block, then least
// squares for the current indices, then single steps around the result.
template <class Codec>
class EndpointSearch
{
public:
    using Color = std::array<std::int32_t, Codec::kChannels>;
    using Codes = std::array<Color, 2>;
    using Entries = std::array<Color, Codec::kEntries>;

    struct Result
    {
        Codes codes{};
        std::array<std::uint8_t, 16> indices{};
        std::int64_t error = std::numeric_limits<std::int64_t>::max();
    };

    // first: channel of the texels that is channel 0 of the codec. mask: which texels count.
    EndpointSearch(const Codec& codec, const BlockTexels& texels, std::size_t first, std::uint32_t mask) noexcept
        : m_codec(codec), m_mask(mask)
    {
        for (std::size_t i = 0; i < 16; ++i)
        {
            for (std::size_t c = 0; c < Codec::kChannels; ++c)
            {
                m_values[i][c] = texels[i][first + c];
            }
        }
    }

    Result Run(std::uint32_t refinePasses) const noexcept
    {
        Result best = Evaluate(Quantize(Axis()));
        for (std::uint32_t pass = 0; pass < refinePasses && best.error != 0; ++pass)
        {
            Keep(best, Quantize(LeastSquares(best)));
        }
        for (std::size_t endpoint = 0; endpoint < 2 && best.error != 0; ++endpoint)
        {
            for (std::size_t channel = 0; channel < Codec::kChannels; ++channel)
            {
                for (const int step : {-1, 1})
                {
                    Codes codes = best.codes;
                    codes[endpoint][channel] += step;
                    if (codes[endpoint][channel] >= 0 && codes[endpoint][channel] <= m_codec.MaxCode(channel))
                    {
                        Keep(best, codes);
                    }
                }
            }
        }
        return best;
    }

private:
    void Keep(Result& best, const Codes& codes) const noexcept
    {
        const Result candidate = Evaluate(codes);
        if (candidate.error < best.error)
        {
            best = candidate;
        }
    }

    Result Evaluate(const Codes& codes) const noexcept
    {
        Entries palette{};
        m_codec.Palette(codes, palette);
        Result result;
        result.codes = codes;
        result.error = 0;
        for (std::size_t i = 0; i < 16; ++i)
        {
            if ((m_mask >> i & 1u) == 0)
            {
                continue;
            }
            std::int64_t bestError = std::numeric_limits<std::int64_t>::max();
            for (std::size_t entry = 0; entry < Codec::kEntries; ++entry)
            {
                std::int64_t error = 0;
                for (std::size_t c = 0; c < Codec::kChannels; ++c)
                {
                    const std::int64_t difference = m_values[i][c] - palette[entry][c];
                    error += difference * difference;
                }
                if (error < bestError)
                {
                    bestError = error;
                    result.indices[i] = static_cast<std::uint8_t>(entry);
                }
            }
            result.error += bestError;
        }
        return result;
    }

    // Opposite corners of the bounds, joined as the channels correlate with the widest one.
    Codes Axis() const noexcept
    {
        Color low{};
        Color high{};
        std::array<std::int64_t, Codec::kChannels> sum{};
        std::int64_t count = 0;
        for (std::size_t i = 0; i < 16; ++i)
        {
            if ((m_mask >> i & 1u) == 0)
            {
                continue;
            }
            for (std::size_t c = 0; c < Codec::kChannels; ++c)
            {
                low[c] = count == 0 || m_values[i][c] < low[c] ? m_values[i][c] : low[c];
                high[c] = count == 0 || m_values[i][c] > high[c] ? m_values[i][c] : high[c];
                sum[c] += m_values[i][c];
            }
            ++count;
        }
        std::size_t widest = 0;
        for (std::size_t c = 1; c < Codec::kChannels; ++c)
        {
            widest = high[c] - low[c] > high[widest] - low[widest] ? c : widest;
        }
        Codes corners{low, high};
        for (std::size_t c = 0; c < Codec::kChannels; ++c)
        {
            std::int64_t covariance = 0;
            for (std::size_t i = 0; i < 16; ++i)
            {
                if ((m_mask >> i & 1u) != 0)
                {
                    covariance += (m_values[i][c] * count - sum[c]) * (m_values[i][widest] * count - sum[widest]);
                }
            }
            if (covariance < 0)
            {
                corners[0][c] = high[c];
                corners[1][c] = low[c];
            }
        }
        return corners;
    }

    // The values of the endpoints that minimize the error for the indices of current.
    Codes LeastSquares(const Result& current) const noexcept
    {
        std::int64_t a = 0;
        std::int64_t b = 0;
        std::int64_t c = 0;
        std::array<std::int64_t, Codec::kChannels> x{};
        std::array<std::int64_t, Codec::kChannels> y{};
        for (std::size_t i = 0; i < 16; ++i)
        {
            if ((m_mask >> i & 1u) == 0)
            {
                continue;
            }
            const std::int64_t high = Codec::kWeights[current.indices[i]];
            const std::int64_t low = Codec::kDenominator - high;
            a += low * low;
            b += low * high;
            c += high * high;
            for (std::size_t channel = 0; channel < Codec::kChannels; ++channel)
            {
                x[channel] += low * m_values[i][channel];
                y[channel] += high * m_values[i][channel];
            }
        }
        const std::int64_t determinant = a * c - b * b; // Never negative.
        Codes values{};
        for (std::size_t channel = 0; channel < Codec::kChannels; ++channel)
        {
            if (determinant == 0)
            {
                // Every texel uses the same entry: nothing to solve.
                return Axis();
            }
            const auto solve = [determinant](std::int64_t numerator) {
                const std::int64_t scaled = numerator * Codec::kDenominator;
                const std::int64_t half = determinant / 2;
                const std::int64_t value = scaled >= 0 ? (scaled + half) / determinant : 0;
                return static_cast<std::int32_t>(value > 0xFFFF ? 0xFFFF : value);
            };
            values[0][channel] = solve(c * x[channel] - b * y[channel]);
            values[1][channel] = solve(a * y[channel] - b * x[channel]);
        }
        return values;
    }

    Codes Quantize(const Codes& values) const noexcept
    {
        Codes codes{};
        for (std::size_t endpoint = 0; endpoint < 2; ++endpoint)
        {
            for (std::size_t c = 0; c < Codec::kChannels; ++c)
            {
                codes[endpoint][c] = m_codec.Quantize(values[endpoint][c], endpoint, c);
            }
        }
        return codes;
    }

    const Codec& m_codec;
    std::array<Color, 16> m_values{};
    std::uint32_t m_mask;
};

} // namespace reality::cooker
