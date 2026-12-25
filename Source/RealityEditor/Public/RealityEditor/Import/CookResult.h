#pragma once

#include <RealityEditor/Import/CookedState.h>

#include <string>
#include <vector>

namespace reality::editor
{

// How a job of a CookQueue ended.
struct CookResult
{
    bool m_isImport = false;
    std::vector<std::string> m_errors{}; // Empty: it succeeded.
    std::vector<std::string> m_assets{}; // Of an import, the paths of the new assets in the project.
    CookedState m_cooked{}; // The new ones, only if it succeeded.
    std::string m_summary{}; // What the cooker said of its cache.
};

} // namespace reality::editor
