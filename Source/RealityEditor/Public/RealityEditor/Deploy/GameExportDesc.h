#pragma once

#include <chrono>
#include <filesystem>

namespace reality::editor
{

// How a GameExport runs the cooker.
struct GameExportDesc
{
    std::filesystem::path m_cooker{}; // The executable of AssetCooker.
    std::filesystem::path m_project{}; // ProjectLayout::GetRoot.
    std::filesystem::path m_library{}; // ProjectLayout::GetLibraryDirectory: the editor may have one of its own.
    std::chrono::seconds m_timeout{3600}; // sys.Editor.Export.TimeoutSeconds.
};

} // namespace reality::editor
