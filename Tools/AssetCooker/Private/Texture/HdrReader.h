#pragma once

#include <Texture/DecodedImage.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>

namespace reality::cooker
{

// Radiance RGBE (.hdr), flat or with the per component run length encoding.
// Source: https://radsite.lbl.gov/radiance/refer/filefmts.pdf
class HdrReader
{
public:
    static std::optional<DecodedImage> Read(std::span<const std::byte> file, std::uint64_t maxPixels,
                                            std::string& error);
};

} // namespace reality::cooker
