#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace reality::core
{

// Conversion between std::filesystem::path and the UTF-8 strings used by the engine.
// Never use path(std::string) or path::string(): on Windows they use the ANSI code page.
class Paths
{
public:
    // Empty result for malformed UTF-8 or embedded NUL characters.
    static std::optional<std::filesystem::path> FromUtf8(std::string_view utf8);

    // Uses '/' as separator. Empty result if the native name is not valid Unicode.
    static std::optional<std::string> ToUtf8(const std::filesystem::path& path);
};

} // namespace reality::core
