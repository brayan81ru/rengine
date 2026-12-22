#include <Texture/HdrReader.h>

#include <Texture/ImageSizeLimit.h>

#include <array>
#include <charconv>
#include <cmath>
#include <string_view>
#include <vector>

namespace reality::cooker
{

namespace
{

constexpr std::size_t kMaxLineLength = 1024;

bool ReadLine(std::string_view text, std::size_t& offset, std::string_view& line) noexcept
{
    const std::size_t end = text.find('\n', offset);
    if (end == std::string_view::npos || end - offset > kMaxLineLength)
    {
        return false;
    }
    line = text.substr(offset, end - offset);
    offset = end + 1;
    return true;
}

bool ReadSide(std::string_view& line, std::string_view prefix, std::uint32_t& value) noexcept
{
    if (!line.starts_with(prefix))
    {
        return false;
    }
    line.remove_prefix(prefix.size());
    const auto result = std::from_chars(line.data(), line.data() + line.size(), value);
    if (result.ec != std::errc())
    {
        return false;
    }
    line.remove_prefix(static_cast<std::size_t>(result.ptr - line.data()));
    return true;
}

std::uint32_t Byte(std::span<const std::byte> data, std::size_t offset) noexcept
{
    return std::to_integer<std::uint32_t>(data[offset]);
}

// One row of RGBE bytes. False if the data ends or a run goes past the row.
bool ReadRow(std::span<const std::byte> file, std::size_t& offset, std::vector<std::uint8_t>& row)
{
    const std::size_t width = row.size() / 4;
    const bool encoded = width >= 8 && width <= 0x7FFF && file.size() - offset >= 4 && Byte(file, offset) == 2 &&
                         Byte(file, offset + 1) == 2 &&
                         (Byte(file, offset + 2) << 8 | Byte(file, offset + 3)) == width;
    if (!encoded)
    {
        if (row.size() > file.size() - offset)
        {
            return false;
        }
        for (std::uint8_t& value : row)
        {
            value = static_cast<std::uint8_t>(Byte(file, offset++));
        }
        return true;
    }
    offset += 4;
    for (std::size_t channel = 0; channel < 4; ++channel)
    {
        std::size_t x = 0;
        while (x < width)
        {
            if (file.size() - offset < 2)
            {
                return false;
            }
            std::size_t count = Byte(file, offset++);
            const bool repeated = count > 128;
            count = repeated ? count - 128 : count;
            if (count == 0 || count > width - x || (repeated ? 1 : count) > file.size() - offset)
            {
                return false;
            }
            for (std::size_t i = 0; i < count; ++i, ++x)
            {
                row[x * 4 + channel] = static_cast<std::uint8_t>(Byte(file, repeated ? offset : offset + i));
            }
            offset += repeated ? 1 : count;
        }
    }
    return true;
}

} // namespace

std::optional<DecodedImage> HdrReader::Read(std::span<const std::byte> file, std::uint64_t maxPixels,
                                            std::string& error)
{
    const auto fail = [&error](const char* reason) -> std::optional<DecodedImage> {
        error = std::string("corrupt or unsupported HDR: ") + reason;
        return std::nullopt;
    };
    const std::string_view text(reinterpret_cast<const char*>(file.data()), file.size());
    std::size_t offset = 0;
    std::string_view line;
    if (!ReadLine(text, offset, line) || (!line.starts_with("#?RADIANCE") && !line.starts_with("#?RGBE")))
    {
        return fail("it has no Radiance signature");
    }
    bool rgbe = false;
    while (true)
    {
        if (!ReadLine(text, offset, line))
        {
            return fail("the header is truncated");
        }
        if (line.empty())
        {
            break;
        }
        rgbe = rgbe || line == "FORMAT=32-bit_rle_rgbe";
    }
    if (!rgbe)
    {
        return fail("only the 32-bit_rle_rgbe format is supported");
    }

    std::uint32_t width = 0;
    std::uint32_t height = 0;
    bool bottomUp = false;
    if (!ReadLine(text, offset, line))
    {
        return fail("the resolution is missing");
    }
    bottomUp = line.starts_with("+Y ");
    if (!ReadSide(line, bottomUp ? "+Y " : "-Y ", height) || !ReadSide(line, " +X ", width) || !line.empty())
    {
        return fail("the resolution is malformed or of an unsupported orientation");
    }
    if (!ImageSizeLimit::Check(width, height, maxPixels, error))
    {
        return std::nullopt;
    }

    DecodedImage image;
    image.width = width;
    image.height = height;
    image.isFloat = true;
    image.rgba.resize(static_cast<std::size_t>(width) * height * 4);
    std::vector<std::uint8_t> row(static_cast<std::size_t>(width) * 4);
    for (std::size_t y = 0; y < height; ++y)
    {
        if (!ReadRow(file, offset, row))
        {
            return fail("the pixels are truncated or have a bad run");
        }
        float* target = image.rgba.data() + (bottomUp ? height - 1 - y : y) * width * 4;
        for (std::size_t x = 0; x < width; ++x, target += 4)
        {
            const int exponent = row[x * 4 + 3];
            const float scale = exponent != 0 ? std::ldexp(1.0f, exponent - 136) : 0.0f; // Exact.
            for (std::size_t c = 0; c < 3; ++c)
            {
                target[c] = static_cast<float>(row[x * 4 + c]) * scale;
            }
            target[3] = 1.0f;
        }
    }
    return image;
}

} // namespace reality::cooker
