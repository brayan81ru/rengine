#pragma once

#include <cstdint>
#include <filesystem>
#include <string>

namespace reality::editor
{

// A project to copy. See ProjectTemplates.
struct ProjectTemplate
{
    std::filesystem::path m_directory{};
    std::string m_name{}; // "3D Scene"
    std::string m_description{};
    std::int32_t m_order = 0; // In the list; then, by name. The first one is the default.
};

} // namespace reality::editor
