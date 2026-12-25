#pragma once

#include <string>

namespace reality::core
{

// What Project.rproject says of a project. Everything else that is configured is in ProjectSettings/, see ProjectLayout.
struct ProjectDescriptor
{
    std::string m_name{}; // UTF-8, see ProjectFile::IsValidName. Shown to the user, and the name of the deployed game.

    // Version of the engine that saved it last, such as "0.1.0". Informative: the editor warns before opening a project of a
    // newer engine. May be empty.
    std::string m_engineVersion{};

    friend bool operator==(const ProjectDescriptor&, const ProjectDescriptor&) = default;
};

} // namespace reality::core
