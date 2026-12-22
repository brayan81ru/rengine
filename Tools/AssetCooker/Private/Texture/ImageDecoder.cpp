#include <Texture/ImageDecoder.h>

#include <Output/LogicalPath.h>
#include <Texture/ExrReader.h>
#include <Texture/HdrReader.h>
#include <Texture/StbImageReader.h>
#include <Texture/TgaReader.h>
#include <Texture/TiffReader.h>

#include <algorithm>
#include <cmath>

namespace reality::cooker
{

namespace
{

constexpr float kMaxHalf = 65504.0f;

bool StartsWith(std::span<const std::byte> data, std::string_view signature) noexcept
{
    return data.size() >= signature.size() &&
           std::equal(signature.begin(), signature.end(), data.begin(),
                      [](char c, std::byte b) { return static_cast<std::byte>(c) == b; });
}

} // namespace

bool ImageDecoder::IsImagePath(std::string_view path)
{
    const std::string lower = LogicalPath::ToLower(path);
    for (const std::string_view extension : {".png", ".jpg", ".jpeg", ".tga", ".tif", ".tiff", ".hdr", ".exr"})
    {
        if (lower.ends_with(extension))
        {
            return true;
        }
    }
    return false;
}

std::optional<DecodedImage> ImageDecoder::Decode(std::span<const std::byte> file, std::string_view name,
                                                 std::uint64_t maxPixels, std::string& error, std::string& warning)
{
    std::optional<DecodedImage> image;
    if (file.empty() || file.size() > 0x7FFFFFFF)
    {
        error = file.empty() ? "the image file is empty" : "the image file is larger than 2 GiB";
        return std::nullopt;
    }
    if (LogicalPath::ToLower(name).ends_with(".tga"))
    {
        image = TgaReader::Read(file, maxPixels, error);
    }
    else if (StartsWith(file, "\x89PNG") || StartsWith(file, "\xFF\xD8"))
    {
        image = StbImageReader::Read(file, maxPixels, error);
    }
    else if (StartsWith(file, "II") || StartsWith(file, "MM"))
    {
        image = TiffReader::Read(file, maxPixels, error);
    }
    else if (StartsWith(file, "#?"))
    {
        image = HdrReader::Read(file, maxPixels, error);
    }
    else if (StartsWith(file, "\x76\x2F\x31\x01"))
    {
        image = ExrReader::Read(file, maxPixels, error, warning);
    }
    else
    {
        error = "the content is not an image of a supported format";
    }

    if (image && image->isFloat)
    {
        bool replaced = false;
        for (float& value : image->rgba)
        {
            if (!std::isfinite(value))
            {
                value = value > 0.0f ? kMaxHalf : value < 0.0f ? -kMaxHalf : 0.0f;
                replaced = true;
            }
        }
        if (replaced)
        {
            warning = "the image has values that are not finite, which were replaced";
        }
    }
    return image;
}

} // namespace reality::cooker
