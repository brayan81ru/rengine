#pragma once

#include <Project/ExportRequest.h>

namespace reality::cooker
{

class CookReport;
struct CookSettings;

// Makes a folder with the game: Player, renamed as the project, and the Game/ of core::GameContentLocator. In the cooker, so
// that the editor and the CI export with the same command; the editor only launches it.
//
// - It cooks the profile first, into the Library/ of the project and with its cache.
// - It copies what is in the manifest, never folders: a source or a .rmeta cannot slip in.
// - Of ProjectSettings/, only Engine.ini without the CVars sys.Editor.* and sys.Cooker.*, Scalability.ini and Layers.ini.
// - It fails without a startup scene, or if that scene or something that it needs is not in the manifest.
// - It writes in a folder next to the output and replaces the previous export at the end: one that fails leaves the previous
//   one as it was. It only replaces an empty folder or an export of its own.
// - The output cannot be the project, contain it, or be in its Assets/, ProjectSettings/, Library/ or UserSettings/.
//
// Stateless. Threads: any, but one at a time on a project.
class ProjectExporter
{
public:
    ProjectExporter() = delete;

    // false, with the reasons in report.
    static bool Run(const ExportRequest& request, const CookSettings& settings, CookReport& report);
};

} // namespace reality::cooker
