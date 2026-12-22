#include <Texture/StbImageReader.h>

#include <Texture/ImageSizeLimit.h>
#include <Texture/ImageValidator.h>

#include <memory>

// The implementation lives here, private to this file.
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#define STBI_NO_SIMD
#define STBI_NO_LINEAR
#define STBI_NO_HDR
#define STBI_MAX_DIMENSIONS 65535
#if defined(_MSC_VER)
#pragma warning(push, 0)
#pragma warning(disable : 4505) // Unreferenced functions of a static implementation.
#elif defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wshadow"
#endif
#include <stb_image.h>
#if defined(_MSC_VER)
#pragma warning(pop)
#elif defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

namespace reality::cooker
{

std::optional<DecodedImage> StbImageReader::Read(std::span<const std::byte> file, std::uint64_t maxPixels,
                                                 std::string& error)
{
    if (!ImageValidator::Validate(file, error))
    {
        return std::nullopt;
    }
    const auto* data = reinterpret_cast<const stbi_uc*>(file.data());
    const int size = static_cast<int>(file.size());
    int width = 0;
    int height = 0;
    int channels = 0;
    const auto fail = [&error]() -> std::optional<DecodedImage> {
        const char* reason = stbi_failure_reason();
        error = std::string("corrupt or unsupported image: ") + (reason != nullptr ? reason : "unknown reason");
        return std::nullopt;
    };
    if (stbi_info_from_memory(data, size, &width, &height, &channels) == 0)
    {
        return fail();
    }
    if (!ImageSizeLimit::Check(static_cast<std::uint64_t>(width), static_cast<std::uint64_t>(height), maxPixels, error))
    {
        return std::nullopt;
    }

    DecodedImage image;
    const auto copy = [&image, &width, &height](const auto* pixels, float scale) {
        image.width = static_cast<std::uint32_t>(width);
        image.height = static_cast<std::uint32_t>(height);
        image.rgba.resize(static_cast<std::size_t>(image.width) * image.height * 4);
        for (std::size_t i = 0; i < image.rgba.size(); ++i)
        {
            image.rgba[i] = static_cast<float>(pixels[i]) / scale;
        }
    };
    if (stbi_is_16_bit_from_memory(data, size) != 0)
    {
        const std::unique_ptr<stbi_us, void (*)(void*)> pixels(
            stbi_load_16_from_memory(data, size, &width, &height, &channels, 4), &stbi_image_free);
        if (!pixels)
        {
            return fail();
        }
        copy(pixels.get(), 65535.0f);
    }
    else
    {
        const std::unique_ptr<stbi_uc, void (*)(void*)> pixels(
            stbi_load_from_memory(data, size, &width, &height, &channels, 4), &stbi_image_free);
        if (!pixels)
        {
            return fail();
        }
        copy(pixels.get(), 255.0f);
    }
    image.isGray = channels <= 2;
    return image;
}

} // namespace reality::cooker
