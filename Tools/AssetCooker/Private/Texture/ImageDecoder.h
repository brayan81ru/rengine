#pragma once

#include <Texture/DecodedImage.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace reality::cooker
{

// Reads any of the source image formats.
class ImageDecoder
{
public:
    // Lower case or not: ".png", ".jpg", ".jpeg", ".tga", ".tif", ".tiff", ".hdr" or ".exr".
    static bool IsImagePath(std::string_view path);

    // The reader is chosen by the signature of the content, and TGA, which has none, by the name.
    // Floating point values that are not finite are replaced, with a warning.
    static std::optional<DecodedImage> Decode(std::span<const std::byte> file, std::string_view name,
                                              std::uint64_t maxPixels, std::string& error, std::string& warning);
};

} // namespace reality::cooker
