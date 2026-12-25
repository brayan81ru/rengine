#pragma once

#include <filesystem>
#include <string>

namespace reality::editor
{

// See ProjectCreator.
struct ProjectCreateDesc
{
    std::string m_name{}; // Of the project and of its folder. See core::ProjectFile::IsValidName.
    std::filesystem::path m_parent{}; // Exists. The project is m_parent/m_name.
    std::filesystem::path m_template{}; // ProjectTemplate::m_directory.
    std::string m_engineVersion{};
};

} // namespace reality::editor
