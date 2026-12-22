#include <Texture/TgaReader.h>

#include <Texture/ImageSizeLimit.h>

#include <algorithm>
#include <array>
#include <vector>

namespace reality::cooker
{

namespace
{

constexpr std::size_t kHeaderSize = 18;

std::uint32_t Byte(std::span<const std::byte> data, std::size_t offset) noexcept
{
    return std::to_integer<std::uint32_t>(data[offset]);
}

std::uint32_t Word(std::span<const std::byte> data, std::size_t offset) noexcept
{
    return Byte(data, offset) | Byte(data, offset + 1) << 8;
}

// A pixel or color map entry of 15, 16, 24 or 32 bits, stored BGR(A).
std::array<float, 4> Color(std::span<const std::byte> data, std::size_t offset, std::uint32_t bits, bool alphaBit)
{
    if (bits <= 16)
    {
        const std::uint32_t value = Word(data, offset);
        const auto channel = [value](std::uint32_t shift) {
            return static_cast<float>((value >> shift) & 31u) / 31.0f;
        };
        return {channel(10), channel(5), channel(0), !alphaBit || (value & 0x8000u) != 0 ? 1.0f : 0.0f};
    }
    const auto channel = [&data, offset](std::size_t i) {
        return static_cast<float>(Byte(data, offset + i)) / 255.0f;
    };
    return {channel(2), channel(1), channel(0), bits == 32 ? channel(3) : 1.0f};
}

} // namespace

std::optional<DecodedImage> TgaReader::Read(std::span<const std::byte> file, std::uint64_t maxPixels,
                                            std::string& error)
{
    const auto fail = [&error](const char* reason) -> std::optional<DecodedImage> {
        error = std::string("corrupt or unsupported TGA: ") + reason;
        return std::nullopt;
    };
    if (file.size() < kHeaderSize)
    {
        return fail("the file is truncated");
    }
    const std::uint32_t idLength = Byte(file, 0);
    const std::uint32_t mapType = Byte(file, 1);
    const std::uint32_t type = Byte(file, 2);
    const std::uint32_t mapFirst = Word(file, 3);
    const std::uint32_t mapLength = Word(file, 5);
    const std::uint32_t mapBits = Byte(file, 7);
    const std::uint32_t width = Word(file, 12);
    const std::uint32_t height = Word(file, 14);
    const std::uint32_t bits = Byte(file, 16);
    const std::uint32_t descriptor = Byte(file, 17);
    const bool encoded = type >= 9;
    const std::uint32_t kind = encoded ? type - 8 : type; // 1 mapped, 2 true color, 3 gray.

    const bool validKind = (kind == 1 && mapType == 1 && bits == 8) ||
                           (kind == 2 && (bits == 15 || bits == 16 || bits == 24 || bits == 32)) ||
                           (kind == 3 && bits == 8);
    const bool validMap = mapType == 0 || (mapType == 1 && (mapBits == 15 || mapBits == 16 || mapBits == 24 ||
                                                            mapBits == 32));
    if (!validKind || !validMap || (descriptor & 0xC0u) != 0)
    {
        return fail("the header is not one of a supported image");
    }
    if (!ImageSizeLimit::Check(width, height, maxPixels, error))
    {
        return std::nullopt;
    }

    const std::size_t entrySize = mapType == 1 ? (mapBits + 7) / 8 : 0;
    const std::size_t mapOffset = kHeaderSize + idLength;
    const std::size_t dataOffset = mapOffset + entrySize * mapLength;
    if (dataOffset > file.size())
    {
        return fail("the file is truncated");
    }

    // The pixels of the file, without compression.
    const std::size_t pixelSize = (bits + 7) / 8;
    const std::size_t pixelCount = static_cast<std::size_t>(width) * height;
    std::vector<std::byte> pixels;
    pixels.reserve(pixelCount * pixelSize);
    std::size_t offset = dataOffset;
    while (pixels.size() < pixelCount * pixelSize)
    {
        std::size_t count = pixelCount;
        bool repeated = false;
        if (encoded)
        {
            if (offset >= file.size())
            {
                return fail("the file is truncated");
            }
            const std::uint32_t packet = Byte(file, offset++);
            repeated = (packet & 0x80u) != 0;
            count = (packet & 0x7Fu) + 1;
        }
        const std::size_t stored = (repeated ? 1 : count) * pixelSize;
        if (count > pixelCount - pixels.size() / pixelSize)
        {
            return fail("a run goes past the image");
        }
        if (stored > file.size() - offset)
        {
            return fail("the file is truncated");
        }
        const auto first = file.begin() + static_cast<std::ptrdiff_t>(offset);
        for (std::size_t i = 0; i < (repeated ? count : 1); ++i)
        {
            pixels.insert(pixels.end(), first, first + static_cast<std::ptrdiff_t>(stored));
        }
        offset += stored;
    }

    DecodedImage image;
    image.width = width;
    image.height = height;
    image.rgba.resize(pixelCount * 4);
    image.isGray = kind == 3;
    const bool topDown = (descriptor & 0x20u) != 0;
    const bool rightToLeft = (descriptor & 0x10u) != 0;
    const bool alphaBit = (descriptor & 0x0Fu) != 0;
    for (std::size_t y = 0; y < height; ++y)
    {
        for (std::size_t x = 0; x < width; ++x)
        {
            const std::size_t source = (y * width + x) * pixelSize;
            std::array<float, 4> color{};
            if (kind == 2)
            {
                color = Color(pixels, source, bits, alphaBit);
            }
            else if (kind == 3)
            {
                const float gray = static_cast<float>(Byte(pixels, source)) / 255.0f;
                color = {gray, gray, gray, 1.0f};
            }
            else
            {
                const std::uint32_t index = Byte(pixels, source);
                if (index < mapFirst || index - mapFirst >= mapLength)
                {
                    return fail("a color index is outside the color map");
                }
                color = Color(file, mapOffset + (index - mapFirst) * entrySize, mapBits, alphaBit);
            }
            const std::size_t row = topDown ? y : height - 1 - y;
            const std::size_t column = rightToLeft ? width - 1 - x : x;
            std::copy(color.begin(), color.end(),
                      image.rgba.begin() + static_cast<std::ptrdiff_t>((row * width + column) * 4));
        }
    }
    return image;
}

} // namespace reality::cooker
