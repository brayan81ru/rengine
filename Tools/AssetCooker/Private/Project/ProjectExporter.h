#pragma once

#include <Project/ExportRequest.h>
#include <Project/ExportResult.h>

#include <functional>
#include <optional>
#include <string_view>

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
// - The output is that of ExportOutput: one that fails leaves the previous export as it was.
//
// Stateless. Threads: any, but one at a time on a project.
class ProjectExporter
{
public:
    ProjectExporter() = delete;

    // Empty, with the reasons in report. onStage: what starts, for a person.
    static std::optional<ExportResult> Run(const ExportRequest& request, const CookSettings& settings, CookReport& report,
                                           const std::function<void(std::string_view)>& onStage);
};

} // namespace reality::cooker
