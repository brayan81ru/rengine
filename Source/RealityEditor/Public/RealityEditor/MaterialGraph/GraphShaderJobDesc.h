#pragma once

#include <chrono>
#include <filesystem>

namespace reality::core
{
class MaterialShaderRegistry;
}

namespace reality::editor
{

// What GraphShaderJob needs from the application.
struct GraphShaderJobDesc
{
    std::filesystem::path m_cooker{}; // The executable of AssetCooker. Empty: there is no preview of changes in the code.
    std::filesystem::path m_workDirectory{}; // Of the project, in its Library: the files of the job. It is created.
    std::filesystem::path m_cacheDirectory{}; // The --shader-cache that CookQueue also gives to the cooker.
    // Of the shader bases, to read what was compiled. Not null, frozen; it must outlive the job.
    const core::MaterialShaderRegistry* m_shaders = nullptr;
    std::chrono::milliseconds m_timeout{}; // Positive. CVar sys.Editor.MaterialGraph.CompileTimeout.
};

} // namespace reality::editor
