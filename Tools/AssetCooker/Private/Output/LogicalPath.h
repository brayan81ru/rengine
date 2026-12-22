#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace reality::cooker
{

// Rules of docs/formats/README.md, "Identificador de asset".
class LogicalPath
{
public:
    static bool IsValid(std::string_view path) noexcept;

    // ASCII only: valid paths have nothing else.
    static std::string ToLower(std::string_view text);

    // A file name, without extension, for a secondary asset named after something of the source, which
    // may be any text: invalid characters become '_', and a number is added if the name (ignoring case)
    // is already in used, where the result is appended. index names what has no name.
    static std::string UniqueFileName(std::string_view name, std::size_t index, std::vector<std::string>& used);
};

} // namespace reality::cooker
