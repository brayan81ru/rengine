#pragma once

#include <cstdint>
#include <type_traits>

namespace reality::core
{

// A string in the Strings section of the same file: UTF-8, without terminator and without zeros.
//
// Writers store each distinct string once, in byte order and without gaps, so that equal content
// gives equal bytes. An empty string is {0, 0}, and needs no Strings section.
// Readers check that the range is inside the section, with 64-bit arithmetic, and that it is UTF-8.
struct FileString
{
    std::uint32_t m_offset = 0; // Bytes from the start of the section.
    std::uint32_t m_size = 0; // Bytes.
};

static_assert(sizeof(FileString) == 8);
static_assert(alignof(FileString) == 4);
static_assert(std::is_trivially_copyable_v<FileString> && std::is_standard_layout_v<FileString>);

} // namespace reality::core
