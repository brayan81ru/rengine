#pragma once

#include <cstdint>
#include <string>

namespace reality::cooker
{

// Bounds the memory that an untrusted header can ask for.
class ImageSizeLimit
{
public:
    // False, with the reason in error, if the size is zero or larger than the limits.
    static bool Check(std::uint64_t width, std::uint64_t height, std::uint64_t maxPixels, std::string& error);
};

} // namespace reality::cooker
