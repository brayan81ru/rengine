#pragma once

#include <cstdint>
#include <filesystem>
#include <string>

namespace reality::editor
{

// A row of the Project Hub.
struct RecentProject
{
    std::filesystem::path m_root{}; // Absolute.
    std::filesystem::path m_library{}; // Empty: Library/ in the project. Only the samples of the build have another one.
    std::string m_name{}; // The last one known, for when the project cannot be read.
    std::int64_t m_openedAt = 0; // Seconds since 1970, UTC. 0: never.
};

} // namespace reality::editor
