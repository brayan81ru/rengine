#pragma once

#include <RealityEditor/Project/ProjectTemplate.h>

#include <filesystem>
#include <string_view>
#include <vector>

namespace reality::editor
{

// The templates of the editor: the folders of Templates/, next to the executable. Each one is a whole project, which opens
// and cooks as any other, with a Template.ini besides, a core::IniDocument:
//
//   [Template]
//   Name = 3D Scene
//   Description = A camera, the Sun, a sky and a floor.
//   Order = 0
//
// Stateless. Blocking. Threads: any.
class ProjectTemplates
{
public:
    ProjectTemplates() = delete;

    static constexpr std::string_view kFolder = "Templates";
    static constexpr std::string_view kFileName = "Template.ini";

    // Sorted. A folder without a valid Template.ini and Project.rproject is skipped, with a warning in the log.
    static std::vector<ProjectTemplate> Find(const std::filesystem::path& directory);
};

} // namespace reality::editor
