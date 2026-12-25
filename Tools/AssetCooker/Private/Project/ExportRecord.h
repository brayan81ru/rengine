#pragma once

#include <string>
#include <vector>

namespace reality::cooker
{

// What an export wrote in its output folder. It is what makes that folder one that the next export may replace. See
// ExportRecordFile.
struct ExportRecord
{
    bool m_isComplete = false; // false: of an export that is being made, or was interrupted.
    std::string m_project{}; // ProjectDescriptor::m_name.
    std::string m_profile{};
    std::string m_platform{}; // As CookPlatforms names it.
    std::string m_engineVersion{};
    std::vector<std::string> m_files{}; // Relative to the output folder, with '/', sorted. Without the record itself.
};

} // namespace reality::cooker
