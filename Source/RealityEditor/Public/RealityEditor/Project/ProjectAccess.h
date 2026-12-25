#pragma once

#include <cstdint>

namespace reality::editor
{

// How EditorProject opens a project.
enum class ProjectAccess : std::uint8_t
{
    Edit, // Only one editor at a time.
    ReadOnly, // Unattended runs, such as --screenshot without --import: they work with the project open in another editor.
};

} // namespace reality::editor
