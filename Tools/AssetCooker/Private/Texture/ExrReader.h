#pragma once

#include <Texture/DecodedImage.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>

namespace reality::cooker
{

// The first part of an OpenEXR image, through OpenEXR (BSD-3-Clause), as half floats: what BC6H and
// R16G16B16A16Float keep.
class ExrReader
{
public:
    // warning receives what does not stop the cook.
    static std::optional<DecodedImage> Read(std::span<const std::byte> file, std::uint64_t maxPixels,
                                            std::string& error, std::string& warning);
};

} // namespace reality::cooker
