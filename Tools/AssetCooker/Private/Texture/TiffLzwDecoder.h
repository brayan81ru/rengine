#pragma once

#include <cstddef>
#include <span>
#include <vector>

namespace reality::cooker
{

// The LZW of TIFF 6.0, section 13: codes from the high bit, widening one code early.
class TiffLzwDecoder
{
public:
    // Fills out completely. False if the data is damaged or gives less.
    static bool Decode(std::span<const std::byte> data, std::span<std::byte> out);
};

} // namespace reality::cooker
