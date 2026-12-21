#include <RealityCore/Platform/Utf8.h>

#include <cstddef>

namespace reality::core
{

bool Utf8::IsValid(std::string_view text) noexcept
{
    std::size_t index = 0;
    while (index < text.size())
    {
        const auto lead = static_cast<unsigned char>(text[index]);
        std::size_t length = 0;
        // Range of the second byte; it is what excludes overlongs, surrogates and > U+10FFFF.
        unsigned char low = 0x80;
        unsigned char high = 0xBF;
        if (lead <= 0x7F)
        {
            length = 1;
        }
        else if (lead >= 0xC2 && lead <= 0xDF)
        {
            length = 2;
        }
        else if (lead >= 0xE0 && lead <= 0xEF)
        {
            length = 3;
            low = lead == 0xE0 ? 0xA0 : 0x80;
            high = lead == 0xED ? 0x9F : 0xBF;
        }
        else if (lead >= 0xF0 && lead <= 0xF4)
        {
            length = 4;
            low = lead == 0xF0 ? 0x90 : 0x80;
            high = lead == 0xF4 ? 0x8F : 0xBF;
        }
        else
        {
            return false;
        }

        if (length > text.size() - index)
        {
            return false;
        }
        for (std::size_t offset = 1; offset < length; ++offset)
        {
            const auto byte = static_cast<unsigned char>(text[index + offset]);
            if (byte < (offset == 1 ? low : 0x80) || byte > (offset == 1 ? high : 0xBF))
            {
                return false;
            }
        }
        index += length;
    }
    return true;
}

std::size_t Utf8::CompletePrefixLength(std::string_view text) noexcept
{
    // Find the lead byte of the last sequence: a sequence has at most three continuation bytes.
    std::size_t start = text.size();
    while (start > 0 && text.size() - start < 4)
    {
        const auto byte = static_cast<unsigned char>(text[--start]);
        if ((byte & 0xC0) != 0x80)
        {
            const std::size_t length = byte >= 0xF0 ? 4 : byte >= 0xE0 ? 3 : byte >= 0xC0 ? 2 : 1;
            return length > text.size() - start ? start : text.size();
        }
    }
    return text.size();
}

} // namespace reality::core
