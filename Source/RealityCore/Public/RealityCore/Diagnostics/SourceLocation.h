#pragma once

#include <cstdint>
#include <source_location>
#include <string_view>

namespace reality::core
{

// Place in a source file that a log record or an assert refers to. Unlike std::source_location it
// accepts any file and line, such as the ones reported by scripts, shaders or data files.
// The views do not own their text: it must outlive the call that receives the location.
struct SourceLocation
{
    std::string_view m_file{};
    std::uint32_t m_line = 0;
    std::string_view m_function{}; // Empty when unknown.

    // The location of the caller. Do not pass the argument.
    static constexpr SourceLocation Current(
        const std::source_location location = std::source_location::current()) noexcept
    {
        return SourceLocation{location.file_name(), location.line(), location.function_name()};
    }
};

} // namespace reality::core
