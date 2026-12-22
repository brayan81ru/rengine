#include <Texture/ImageSizeLimit.h>

#include <algorithm>

namespace reality::cooker
{

namespace
{

// Beyond it an image could not be reduced to the largest DDS without absurd memory.
constexpr std::uint64_t kMaxSide = 65535;

} // namespace

bool ImageSizeLimit::Check(std::uint64_t width, std::uint64_t height, std::uint64_t maxPixels, std::string& error)
{
    if (width == 0 || height == 0)
    {
        error = "the image has no pixels";
        return false;
    }
    if (width > kMaxSide || height > kMaxSide || width * height > maxPixels)
    {
        error = "the image is larger than sys.Cooker.Texture.MaxMegapixels";
        return false;
    }
    return true;
}

} // namespace reality::cooker
