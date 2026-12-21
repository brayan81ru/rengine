#pragma once

#include <cstddef>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace reality::core
{

// Blocking whole-file access. No newline translation and no BOM handling.
class FileSystem
{
public:
    // Empty result if the path is not a readable regular file.
    static std::optional<std::vector<std::byte>> ReadBinary(const std::filesystem::path& path);
    static std::optional<std::string> ReadText(const std::filesystem::path& path);

    // Creates or truncates. The parent directory must exist.
    static bool WriteBinary(const std::filesystem::path& path, std::span<const std::byte> data);
    static bool WriteText(const std::filesystem::path& path, std::string_view text);
};

} // namespace reality::core
