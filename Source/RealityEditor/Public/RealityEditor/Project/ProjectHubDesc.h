#pragma once

#include <RealityEditor/Project/ProjectTemplate.h>
#include <RealityEditor/Project/RecentProjects.h>

#include <imgui.h>

#include <filesystem>
#include <string>
#include <vector>

namespace reality::editor
{

// See ProjectHub.
struct ProjectHubDesc
{
    RecentProjects m_recent{};
    std::vector<RecentProject> m_samples{}; // Shown apart. They cannot be removed.
    std::vector<ProjectTemplate> m_templates{};
    ImTextureID m_logo = 0; // The horizontal logo of the editor. 0: its name is written instead.
    float m_logoAspect = 1.0f; // Width over height.
    std::filesystem::path m_newProjectParent{}; // Where a new project goes by default.
    std::string m_engineVersion{};
    std::string m_error{}; // Why the project that was asked for could not be opened.
    bool m_isCreating = false; // Starts in the form of a new project.
};

} // namespace reality::editor
