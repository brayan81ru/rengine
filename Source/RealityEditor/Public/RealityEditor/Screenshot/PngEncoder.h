#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace reality::editor
{

// Makes PNG files without any library, because stb belongs to the cooker: the image goes in stored blocks of deflate, so
// it is not compressed, but any program opens it.
// Source: PNG specification, third edition, W3C, 2025; RFC 1950 (zlib) and RFC 1951 (deflate), section 3.2.4.
//
// Threads: any.
class PngEncoder
{
public:
    PngEncoder() = delete;

    // pixels: RGB of 8 bits in sRGB, from the top row, without padding; width * height * 3 bytes (asserted). Neither side
    // is 0 (asserted). Returns the whole file.
    static std::vector<std::byte> EncodeRgb(std::span<const std::byte> pixels, std::uint32_t width, std::uint32_t height);
};

} // namespace reality::editor
