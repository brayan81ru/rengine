#pragma once

#include <filesystem>

namespace reality::sandbox
{

// Writes the scene of VillageBuilder as a .rscene, with the CVars of SceneSettings as they are: at their defaults, the
// same bytes in every run. After a change of VillageBuilder or VillageCrowd:
//   Sandbox --export-village Projects/Sandbox/Assets/Scenes/Village.rscene
class VillageExport
{
public:
    VillageExport() = delete;

    // assetDirectory: cooked assets. false, logged, if it cannot.
    static bool Write(const std::filesystem::path& assetDirectory, const std::filesystem::path& file);
};

} // namespace reality::sandbox
