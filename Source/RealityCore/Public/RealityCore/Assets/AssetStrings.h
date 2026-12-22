#pragma once

#include <RealityCore/Formats/FileString.h>

#include <cstddef>
#include <span>
#include <string_view>

namespace reality::core
{

// The Strings section of an asset file. See FileString.
//
// Ownership: none; the file must outlive it and the texts it returns.
// Threads: immutable.
class AssetStrings
{
public:
    AssetStrings() noexcept = default; // A file without that section: only the empty string is valid.

    explicit AssetStrings(std::span<const std::byte> section) noexcept
        : m_section(section)
    {
    }

    // Inside the section, UTF-8 and without zeros; {0, 0} if it is empty. The view of each format checks all
    // its strings with this when it is opened.
    [[nodiscard]] bool IsValid(FileString string) const noexcept;

    // string must be valid. Not terminated by a zero.
    std::string_view Get(FileString string) const noexcept
    {
        if (string.m_size == 0)
        {
            return {};
        }
        return {reinterpret_cast<const char*>(m_section.data()) + string.m_offset, string.m_size};
    }

private:
    std::span<const std::byte> m_section;
};

} // namespace reality::core
