#include <Texture/ImageValidator.h>

#include <libdeflate.h>

#include <cstdint>

namespace reality::cooker
{

namespace
{

std::uint32_t Byte(std::span<const std::byte> data, std::size_t offset) noexcept
{
    return std::to_integer<std::uint32_t>(data[offset]);
}

std::uint32_t BigEndian32(std::span<const std::byte> data, std::size_t offset) noexcept
{
    return Byte(data, offset) << 24 | Byte(data, offset + 1) << 16 | Byte(data, offset + 2) << 8 |
           Byte(data, offset + 3);
}

bool ValidatePng(std::span<const std::byte> file, std::string& error)
{
    std::size_t offset = 8;
    while (file.size() - offset >= 12)
    {
        const std::size_t length = BigEndian32(file, offset);
        if (length > file.size() - offset - 12)
        {
            break;
        }
        const std::uint32_t crc = libdeflate_crc32(0, file.data() + offset + 4, length + 4);
        if (crc != BigEndian32(file, offset + 8 + length))
        {
            error = "corrupt PNG: a chunk does not match its CRC";
            return false;
        }
        if (BigEndian32(file, offset + 4) == 0x49454E44) // "IEND"
        {
            return true;
        }
        offset += 12 + length;
    }
    error = "corrupt PNG: the file is truncated";
    return false;
}

bool ValidateJpeg(std::span<const std::byte> file, std::string& error)
{
    // Entropy coded data escapes 0xFF, so an FF D9 after the scan can only be the end of the image.
    bool scan = false;
    for (std::size_t i = 2; i + 1 < file.size(); ++i)
    {
        if (Byte(file, i) != 0xFF)
        {
            continue;
        }
        const std::uint32_t marker = Byte(file, i + 1);
        if (scan && marker == 0xD9)
        {
            return true;
        }
        // Segments with a length are skipped whole: an EXIF thumbnail has markers of its own.
        if (!scan && marker != 0x00 && marker != 0xFF && marker != 0x01 && (marker < 0xD0 || marker > 0xD9) &&
            i + 3 < file.size())
        {
            scan = marker == 0xDA;
            i += 1 + (Byte(file, i + 2) << 8 | Byte(file, i + 3));
        }
    }
    error = "corrupt JPEG: the file is truncated";
    return false;
}

} // namespace

bool ImageValidator::Validate(std::span<const std::byte> file, std::string& error)
{
    if (file.size() >= 8 && BigEndian32(file, 0) == 0x89504E47 && BigEndian32(file, 4) == 0x0D0A1A0A)
    {
        return ValidatePng(file, error);
    }
    if (file.size() >= 3 && Byte(file, 0) == 0xFF && Byte(file, 1) == 0xD8)
    {
        return ValidateJpeg(file, error);
    }
    error = "not a PNG nor a JPEG file";
    return false;
}

} // namespace reality::cooker
