#pragma once

#include <RealityCore/Project/ProjectLayout.h>
#include <RealityEditor/Project/ProjectCreateDesc.h>

#include <optional>
#include <string>

namespace reality::editor
{

// Creates a project from a template: copies its Assets/ and ProjectSettings/ with their .rmeta, so that its scenes find
// their assets, writes a Project.rproject, and a .gitignore with Library/, UserSettings/ and Builds/.
//
// All or nothing: it works in a folder next to the final one and renames it at the end.
//
// Stateless. Blocking. Threads: any.
class ProjectCreator
{
public:
    ProjectCreator() = delete;

    // Why desc cannot be created, for the user, or empty. It only looks: for the form of the Hub, in each change.
    static std::string Validate(const ProjectCreateDesc& desc);

    // Empty, with the reason in error, if Validate fails or something cannot be written. A folder that already exists is only
    // accepted if it is empty.
    static std::optional<core::ProjectLayout> Create(const ProjectCreateDesc& desc, std::string& error);
};

} // namespace reality::editor
