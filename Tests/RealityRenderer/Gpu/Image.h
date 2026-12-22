#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <vector>

// The pixels of a texture of 4 bytes per pixel.
struct Image
{
    using Pixel = std::array<int, 4>;

    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::vector<std::byte> bytes;

    // y: downwards.
    Pixel At(std::uint32_t x, std::uint32_t y) const
    {
        Pixel pixel{};
        for (std::size_t i = 0; i < pixel.size(); ++i)
        {
            pixel[i] = std::to_integer<int>(bytes[(std::size_t{y} * width + x) * 4 + i]);
        }
        return pixel;
    }

    // Within one code in each channel.
    static bool IsClose(const Pixel& a, const Pixel& b)
    {
        for (std::size_t i = 0; i < a.size(); ++i)
        {
            if (std::abs(a[i] - b[i]) > 1)
            {
                return false;
            }
        }
        return true;
    }

    std::uint32_t CountDifferent(const Pixel& expected) const
    {
        std::uint32_t count = 0;
        for (std::uint32_t y = 0; y < height; ++y)
        {
            for (std::uint32_t x = 0; x < width; ++x)
            {
                count += IsClose(At(x, y), expected) ? 0u : 1u;
            }
        }
        return count;
    }
};
