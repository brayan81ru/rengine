#include <Texture/TiffLzwDecoder.h>

#include <array>
#include <cstdint>

namespace reality::cooker
{

namespace
{

constexpr std::uint32_t kClear = 256;
constexpr std::uint32_t kEnd = 257;
constexpr std::uint32_t kTableSize = 4096;

} // namespace

bool TiffLzwDecoder::Decode(std::span<const std::byte> data, std::span<std::byte> out)
{
    // Each string is a previous one plus a byte; it is written backwards through its prefixes.
    std::vector<std::uint16_t> prefix(kTableSize, 0);
    std::vector<std::uint8_t> last(kTableSize, 0);
    std::vector<std::uint8_t> first(kTableSize, 0);
    std::vector<std::uint32_t> length(kTableSize, 0);
    for (std::uint32_t i = 0; i < kClear; ++i)
    {
        last[i] = first[i] = static_cast<std::uint8_t>(i);
        length[i] = 1;
    }

    std::uint32_t next = kEnd + 1;
    std::uint32_t width = 9;
    std::uint32_t previous = kClear;
    std::uint32_t bits = 0;
    std::uint32_t bitCount = 0;
    std::size_t read = 0;
    std::size_t written = 0;
    while (written < out.size())
    {
        while (bitCount < width)
        {
            if (read == data.size())
            {
                return false;
            }
            bits = (bits << 8) | std::to_integer<std::uint32_t>(data[read++]);
            bitCount += 8;
        }
        const std::uint32_t code = (bits >> (bitCount - width)) & ((1u << width) - 1u);
        bitCount -= width;
        if (code == kEnd)
        {
            return false;
        }
        if (code == kClear)
        {
            next = kEnd + 1;
            width = 9;
            previous = kClear;
            continue;
        }
        if (previous == kClear)
        {
            if (code >= kClear)
            {
                return false;
            }
        }
        else
        {
            if (code > next || next >= kTableSize)
            {
                return false;
            }
            prefix[next] = static_cast<std::uint16_t>(previous);
            first[next] = first[previous];
            last[next] = code == next ? first[previous] : first[code];
            length[next] = length[previous] + 1;
            ++next;
            if (next + 1 >= (1u << width) && width < 12)
            {
                ++width;
            }
        }
        const std::size_t size = length[code];
        std::uint32_t entry = code;
        for (std::size_t i = size; i > 0; --i)
        {
            if (written + i - 1 < out.size())
            {
                out[written + i - 1] = static_cast<std::byte>(last[entry]);
            }
            entry = prefix[entry];
        }
        written += size;
        previous = code;
    }
    return true;
}

} // namespace reality::cooker
