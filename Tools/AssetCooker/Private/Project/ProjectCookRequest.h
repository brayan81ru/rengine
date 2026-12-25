#pragma once

#include <Cook/CookRequest.h>

#include <RealityCore/Project/ProjectLayout.h>

#include <string>

namespace reality::cooker
{

// Turns --project into the directories of a CookRequest, so that the build, the CI, the export and a person cook a project in
// the same way:
//
//   AssetCooker --project <dir> [--library <dir>] (--platform <name> | --profile <name>)
//
// The target is required: without one, the output would have no folder in Library/. --source and --output stay for what is
// not a project, such as the branding of the editor.
//
// Stateless. Threads: any.
class ProjectCookRequest
{
public:
    ProjectCookRequest() = delete;

    // Fills the source, output, cache and index directories, and the file of the policy, which in a project is
    // ProjectSettings/Assets.rcook instead of the one of the root of the sources, and the list of pipelines. For --import and --create-metadata, which
    // take no target, only the source. Empty, or what is wrong, such as a directory that was also given by hand.
    [[nodiscard]] static std::string Apply(const core::ProjectLayout& project, CookRequest& request);
};

} // namespace reality::cooker
