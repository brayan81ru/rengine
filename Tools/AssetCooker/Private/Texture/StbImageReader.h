#pragma once

#include <Texture/DecodedImage.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>

namespace reality::cooker
{

// PNG and JPEG through stb_image (MIT). Built without SIMD: the same pixels on every platform.
class StbImageReader
{
public:
    // Empty result, with the reason in error, if the file is not a whole, valid image.
    static std::optional<DecodedImage> Read(std::span<const std::byte> file, std::uint64_t maxPixels,
                                            std::string& error);
};

} // namespace reality::cooker
