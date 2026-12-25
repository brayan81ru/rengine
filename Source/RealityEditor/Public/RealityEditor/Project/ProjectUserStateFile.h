#pragma once

#include <RealityEditor/Project/ProjectUserState.h>

#include <string>
#include <string_view>

namespace reality::editor
{

// The text of UserSettings/State.ini, a core::IniDocument with the section [Editor]. Nothing in it is worth an error: what
// is missing or wrong is as in a new ProjectUserState.
//
// Stateless. Threads: any.
class ProjectUserStateFile
{
public:
    ProjectUserStateFile() = delete;

    static constexpr std::string_view kFileName = "State.ini"; // In ProjectLayout::GetUserSettingsDirectory.

    static ProjectUserState Read(std::string_view text);
    static std::string Write(const ProjectUserState& state);
};

} // namespace reality::editor
