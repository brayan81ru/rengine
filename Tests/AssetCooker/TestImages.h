#pragma once

#include "TiffOptions.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// Image files that the tests generate, one writer per source format. Integer and exact arithmetic
// only, so that their pixels, and with them the cooked bytes, are the same on every platform.
class TestImages
{
public:
    // RGBA, rows from the top.
    static std::vector<std::uint8_t> Gradient(int width, int height, bool transparent = false);

    static std::vector<std::byte> Png(const std::vector<std::uint8_t>& pixels, int width, int height, int channels);
    // A baseline JPEG whose 8 x 8 blocks have one color each, which decodes to flat blocks.
    static std::vector<std::byte> Jpeg(const std::vector<std::uint8_t>& blockColors, int blocksX, int blocksY);
    // Bottom up, BGR(A), as most TGA files.
    static std::vector<std::byte> Tga(const std::vector<std::uint8_t>& pixels, int width, int height, int channels,
                                      bool runLength);
    // pixels: RGBA of 8 bits, converted to what the options ask.
    static std::vector<std::byte> Tiff(const std::vector<std::uint8_t>& pixels, int width, int height,
                                       const TiffOptions& options);
    // texels: R, G, B, E of each pixel.
    static std::vector<std::byte> Hdr(const std::vector<std::uint8_t>& texels, int width, int height, bool runLength);
    // rgba: linear values. Written with ZIP, which is lossless.
    static std::vector<std::byte> Exr(const std::vector<float>& rgba, int width, int height);
};
