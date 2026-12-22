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

    // Fills output with the whole file, into memory that the caller already has. false, with the contents of
    // output undefined, if the path is not a readable regular file of exactly that size.
    [[nodiscard]] static bool ReadExact(const std::filesystem::path& path, std::span<std::byte> output);

    // Creates the directory and its missing parents. true if it exists on return.
    static bool CreateDirectories(const std::filesystem::path& path);

    // Creates or replaces the file atomically: the data goes to a temporary file in the same
    // directory, is flushed to disk and then renamed over the target. On failure the previous
    // file is left untouched. The parent directory must exist.
    // A symbolic link is followed. POSIX permission bits are preserved; on Windows the new file
    // gets the ACL and attributes of a new file. Fails on read-only targets and, on Windows,
    // while another handle without delete sharing (such as a std::ifstream) has the target open.
    // ReadBinary and ReadText count as such a handle while they run: always check the result.
    // Flushing makes each call slow, so do not use it for many small files in a row.
    // A crash during the write may leave a ".reality-*.tmp" file behind.
    [[nodiscard]] static bool WriteBinary(const std::filesystem::path& path, std::span<const std::byte> data);
    [[nodiscard]] static bool WriteText(const std::filesystem::path& path, std::string_view text);
};

} // namespace reality::core
