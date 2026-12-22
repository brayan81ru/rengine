#include <Texture/ExrReader.h>

#include <Texture/ExrMemoryStream.h>
#include <Texture/ImageSizeLimit.h>

#include <OpenEXR/ImfChannelList.h>
#include <OpenEXR/ImfHeader.h>
#include <OpenEXR/ImfRgbaFile.h>

#include <exception>
#include <vector>

namespace reality::cooker
{

std::optional<DecodedImage> ExrReader::Read(std::span<const std::byte> file, std::uint64_t maxPixels,
                                            std::string& error, std::string& warning)
{
    namespace exr = OPENEXR_IMF_NAMESPACE;
    try
    {
        ExrMemoryStream stream(file);
        exr::RgbaInputFile input(stream, 0); // No threads of the library.
        const auto window = input.dataWindow();
        // In 64 bits: the window of a damaged file can hold any integers.
        const long long width = static_cast<long long>(window.max.x) - window.min.x + 1;
        const long long height = static_cast<long long>(window.max.y) - window.min.y + 1;
        if (width <= 0 || height <= 0)
        {
            error = "corrupt or unsupported EXR: empty data window";
            return std::nullopt;
        }
        if (!ImageSizeLimit::Check(static_cast<std::uint64_t>(width), static_cast<std::uint64_t>(height), maxPixels,
                                   error))
        {
            return std::nullopt;
        }
        const exr::Compression compression = input.compression();
        if (compression == exr::DWAA_COMPRESSION || compression == exr::DWAB_COMPRESSION)
        {
            warning = "DWA compression is lossy and its decoder may not give the same pixels on every platform";
        }

        // setFrameBuffer wants the address of pixel (0, 0), which may be outside the data window.
        std::vector<exr::Rgba> pixels(static_cast<std::size_t>(width * height));
        input.setFrameBuffer(exr::ComputeBasePointer(pixels.data(), window), 1, static_cast<std::size_t>(width));
        input.readPixels(window.min.y, window.max.y);

        const exr::ChannelList& channels = input.header().channels();
        DecodedImage image;
        image.width = static_cast<std::uint32_t>(width);
        image.height = static_cast<std::uint32_t>(height);
        image.isFloat = true;
        image.isGray = channels.findChannel("Y") != nullptr && channels.findChannel("RY") == nullptr;
        image.rgba.reserve(pixels.size() * 4);
        for (const exr::Rgba& pixel : pixels)
        {
            image.rgba.insert(image.rgba.end(), {static_cast<float>(pixel.r), static_cast<float>(pixel.g),
                                                 static_cast<float>(pixel.b), static_cast<float>(pixel.a)});
        }
        return image;
    }
    catch (const std::exception& exception)
    {
        error = std::string("corrupt or unsupported EXR: ") + exception.what();
        return std::nullopt;
    }
}

} // namespace reality::cooker
