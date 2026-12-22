#include "Development/HlslFileScanner.h"

#include <RealityCore/Platform/Paths.h>

#include <algorithm>
#include <optional>
#include <system_error>
#include <utility>

namespace reality::rendercore
{

HlslFileScanner::HlslFileScanner(std::filesystem::path root)
    : m_root(std::move(root))
    , m_files(Read())
{
}

std::vector<std::string> HlslFileScanner::Scan()
{
    FileStates files = Read();
    std::vector<std::string> changed;
    for (const auto& [path, state] : files)
    {
        const auto previous = m_files.find(path);
        if (previous == m_files.end() || !(previous->second == state))
        {
            changed.push_back(path);
        }
    }
    std::sort(changed.begin(), changed.end());
    m_files = std::move(files);
    return changed;
}

HlslFileScanner::FileStates HlslFileScanner::Read() const
{
    namespace fs = std::filesystem;
    FileStates files;
    std::error_code error;
    fs::recursive_directory_iterator entry(m_root, fs::directory_options::skip_permission_denied, error);
    // increment reports errors instead of throwing, unlike operator++.
    for (; !error && entry != fs::recursive_directory_iterator(); entry.increment(error))
    {
        const fs::path extension = entry->path().extension();
        std::error_code unreadable;
        if ((extension != ".hlsl" && extension != ".hlsli") || !entry->is_regular_file(unreadable))
        {
            continue;
        }
        const std::optional<std::string> path =
            core::Paths::ToUtf8(entry->path().lexically_relative(m_root));
        if (!path)
        {
            continue;
        }
        FileState state;
        state.time = entry->last_write_time(unreadable);
        if (unreadable)
        {
            continue;
        }
        state.size = entry->file_size(unreadable);
        if (unreadable)
        {
            continue;
        }
        files.emplace(*path, state);
    }
    return files;
}

} // namespace reality::rendercore
