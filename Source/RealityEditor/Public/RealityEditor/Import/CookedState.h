#pragma once

#include <filesystem>
#include <string>

namespace reality::editor
{

// Cooked assets that the editor can use.
struct CookedState
{
    std::filesystem::path m_directory{}; // With the manifest.
    std::filesystem::path m_indexFile{}; // The --index of the cooker.
    std::string m_profile{}; // Deployment profile that it was cooked for. Empty: the platform of the editor.
};

} // namespace reality::editor
