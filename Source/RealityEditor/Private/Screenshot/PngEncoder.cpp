#include <RealityEditor/Screenshot/PngEncoder.h>

#include <RealityCore/Assert/Assert.h>

#include <algorithm>
#include <array>
#include <string_view>

namespace reality::editor
{
namespace
{

constexpr std::size_t kMaxStoredBlock = 65535; // RFC 1951, 3.2.4.
constexpr std::uint32_t kAdlerModulus = 65521; // RFC 1950, 9.

void Put(std::vector<std::byte>& out, std::uint8_t value)
{
    out.push_back(static_cast<std::byte>(value));
}

void PutBigEndian(std::vector<std::byte>& out, std::uint32_t value)
{
    for (int shift = 24; shift >= 0; shift -= 8)
    {
        Put(out, static_cast<std::uint8_t>(value >> shift));
    }
}

// CRC-32 of the PNG specification, annex D.
std::uint32_t Crc(std::span<const std::byte> bytes) noexcept
{
    static const std::array<std::uint32_t, 256> table = [] {
        std::array<std::uint32_t, 256> result{};
        for (std::uint32_t i = 0; i < result.size(); ++i)
        {
            std::uint32_t value = i;
            for (int bit = 0; bit < 8; ++bit)
            {
                value = (value & 1u) != 0 ? 0xEDB88320u ^ (value >> 1) : value >> 1;
            }
            result[i] = value;
        }
        return result;
    }();
    std::uint32_t crc = 0xFFFFFFFFu;
    for (const std::byte byte : bytes)
    {
        crc = table[(crc ^ static_cast<std::uint32_t>(byte)) & 0xFFu] ^ (crc >> 8);
    }
    return crc ^ 0xFFFFFFFFu;
}

void PutChunk(std::vector<std::byte>& out, std::string_view type, std::span<const std::byte> data)
{
    PutBigEndian(out, static_cast<std::uint32_t>(data.size()));
    const std::size_t start = out.size();
    for (const char letter : type)
    {
        Put(out, static_cast<std::uint8_t>(letter));
    }
    out.insert(out.end(), data.begin(), data.end());
    PutBigEndian(out, Crc(std::span(out).subspan(start)));
}

} // namespace

std::vector<std::byte> PngEncoder::EncodeRgb(std::span<const std::byte> pixels, std::uint32_t width,
                                             std::uint32_t height)
{
    REALITY_ASSERT(width != 0 && height != 0);
    const std::size_t rowBytes = static_cast<std::size_t>(width) * 3;
    REALITY_ASSERT(pixels.size() == rowBytes * height);

    // Each row starts with its filter: 0, none.
    std::vector<std::byte> raw;
    raw.reserve((rowBytes + 1) * height);
    for (std::uint32_t row = 0; row < height; ++row)
    {
        Put(raw, 0);
        const auto source = pixels.subspan(row * rowBytes, rowBytes);
        raw.insert(raw.end(), source.begin(), source.end());
    }

    std::vector<std::byte> data;
    data.reserve(raw.size() + (raw.size() / kMaxStoredBlock + 1) * 5 + 6);
    Put(data, 0x78);
    Put(data, 0x01);
    for (std::size_t offset = 0; offset < raw.size(); offset += kMaxStoredBlock)
    {
        const std::size_t size = std::min(kMaxStoredBlock, raw.size() - offset);
        Put(data, offset + size == raw.size() ? 1 : 0); // BFINAL, and BTYPE 00.
        Put(data, static_cast<std::uint8_t>(size));
        Put(data, static_cast<std::uint8_t>(size >> 8));
        Put(data, static_cast<std::uint8_t>(~size));
        Put(data, static_cast<std::uint8_t>(~size >> 8));
        const auto block = std::span(raw).subspan(offset, size);
        data.insert(data.end(), block.begin(), block.end());
    }
    std::uint32_t low = 1;
    std::uint32_t high = 0;
    for (const std::byte byte : raw)
    {
        low = (low + static_cast<std::uint32_t>(byte)) % kAdlerModulus;
        high = (high + low) % kAdlerModulus;
    }
    PutBigEndian(data, (high << 16) | low);

    std::vector<std::byte> header;
    PutBigEndian(header, width);
    PutBigEndian(header, height);
    for (const int value : {8, 2, 0, 0, 0}) // Bits, RGB, deflate, filter method, not interlaced.
    {
        Put(header, static_cast<std::uint8_t>(value));
    }

    std::vector<std::byte> file;
    file.reserve(data.size() + 64);
    for (const int value : {0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A})
    {
        Put(file, static_cast<std::uint8_t>(value));
    }
    PutChunk(file, "IHDR", header);
    PutChunk(file, "IDAT", data);
    PutChunk(file, "IEND", {});
    return file;
}

} // namespace reality::editor
