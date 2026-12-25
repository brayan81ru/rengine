#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace reality::editor
{

// How a GameExport ended.
struct GameExportResult
{
    std::string m_profile{};
    bool m_isCancelled = false; // By the user: nothing to report as a failure. The previous export is still there.
    std::vector<std::string> m_errors{}; // Empty, and not cancelled: it succeeded.
    std::vector<std::string> m_warnings{};
    std::filesystem::path m_executable{}; // Of the exported game, only if it succeeded.
};

} // namespace reality::editor
