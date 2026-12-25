#pragma once

#include <filesystem>
#include <string>

namespace reality::editor
{

// A file that an import brings into the project.
struct ImportFileCopy
{
    std::filesystem::path m_source{}; // The one that the user chose, or one that it names.
    std::string m_target{}; // Relative to the source directory, with '/'.
};

} // namespace reality::editor
