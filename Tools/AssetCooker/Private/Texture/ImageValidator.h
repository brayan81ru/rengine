#pragma once

#include <cstddef>
#include <span>
#include <string>

namespace reality::cooker
{

// Checks that stb_image does not make: it decodes some damaged or cut files without complaining.
class ImageValidator
{
public:
    // PNG: every chunk is whole and has its CRC, up to IEND. JPEG: the image reaches its end marker.
    static bool Validate(std::span<const std::byte> file, std::string& error);
};

} // namespace reality::cooker
