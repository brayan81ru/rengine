#pragma once

#include <RealityEditor/Import/ImportFileCopy.h>

#include <string>
#include <vector>

namespace reality::editor
{

// What an import is going to do, see ImportPlanner. With an error, nothing must be imported.
struct ImportPlan
{
    std::vector<ImportFileCopy> m_copies{};
    std::vector<std::string> m_models{}; // Targets whose materials the cooker has to import.
    std::vector<std::string> m_assets{}; // Targets that are assets of their own, for the browser.
    std::vector<std::string> m_errors{};
};

} // namespace reality::editor
