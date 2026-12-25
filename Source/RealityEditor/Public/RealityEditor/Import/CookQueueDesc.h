#pragma once

#include <RealityEditor/Assets/AssetSourceRoot.h>

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace reality::editor
{

// How a CookQueue runs the cooker.
struct CookQueueDesc
{
    std::filesystem::path m_cooker{}; // The executable of AssetCooker.
    std::filesystem::path m_workDirectory{}; // See CookWorkspace.
    std::vector<AssetSourceRoot> m_roots{}; // At least one without prefix.
    std::string m_platform{}; // Of the editor, as --platform takes it.
    // The --shader-cache of the shaders of material graphs, shared with the preview of the graph editor. Empty: the one
    // inside of the cache of the cooker.
    std::filesystem::path m_shaderCache{};
    std::filesystem::path m_policyFile{}; // The Assets.rcook of a project, outside of the roots. May not exist.
    std::chrono::seconds m_timeout{1800}; // Of each run of the cooker.
    std::uintmax_t m_maxImportBytes = 1024ull * 1024ull * 1024ull; // Of each imported file.
};

} // namespace reality::editor
