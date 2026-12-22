#pragma once

#include <Texture/DecodedImage.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>

namespace reality::cooker
{

// The first image of a TIFF: gray, RGB(A) or palette; 8 or 16 bits, or 16 or 32 bit floating point;
// strips or tiles; no compression, PackBits, LZW or Deflate. Written here because libtiff has a license
// of its own, not in the accepted list.
// Source: https://www.itu.int/itudoc/itu-t/com16/tiff-fx/docs/tiff6.pdf
class TiffReader
{
public:
    static std::optional<DecodedImage> Read(std::span<const std::byte> file, std::uint64_t maxPixels,
                                            std::string& error);
};

} // namespace reality::cooker
