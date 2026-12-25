#pragma once

#include <cstdint>
#include <string>

namespace reality::editor
{

// What the editor remembers of a project for this user. The preferences of the editor, equal in every project, are CVars of
// the User layer, in the data folder of the user.
struct ProjectUserState
{
    std::string m_lastScene{}; // Path relative to Assets/, where it is now. Empty: the startup scene.
    std::string m_cookProfile{}; // Deployment profile that the viewport shows. Empty: the platform of the editor.
    std::int32_t m_documentDetailsWidth = 0; // sys.Editor.Documents.DetailsWidth. 0: not set.

    friend bool operator==(const ProjectUserState&, const ProjectUserState&) = default;
};

} // namespace reality::editor
