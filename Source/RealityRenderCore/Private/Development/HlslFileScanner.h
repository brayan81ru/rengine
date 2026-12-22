#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

namespace reality::rendercore
{

// Finds which .hlsl and .hlsli files below a folder changed between two calls, by time and size.
//
// Threads: one at a time.
class HlslFileScanner
{
public:
    // Takes the current state as the starting point.
    explicit HlslFileScanner(std::filesystem::path root);

    // Files that are new or different since the previous call, relative to the root, UTF-8, with '/' and with
    // extension, sorted. Deleted ones do not count, and count as new if they come back: editors may save by
    // replacing the file. What cannot be read is skipped, without exceptions.
    std::vector<std::string> Scan();

private:
    struct FileState
    {
        std::filesystem::file_time_type time;
        std::uintmax_t size = 0;

        bool operator==(const FileState&) const = default;
    };

    using FileStates = std::unordered_map<std::string, FileState>;

    FileStates Read() const;

    std::filesystem::path m_root;
    FileStates m_files; // By relative path.
};

} // namespace reality::rendercore
