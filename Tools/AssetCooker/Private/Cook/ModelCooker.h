#pragma once

#include <Cook/CookReport.h>
#include <Cook/CookSettings.h>
#include <Cook/SourceFile.h>
#include <Output/CookedAsset.h>

#include <filesystem>
#include <vector>

namespace reality::cooker
{

// Cooks one model in memory: a mesh and one material per material of the source.
class ModelCooker
{
public:
    // Empty result, with the reason in the report, if the model cannot be cooked.
    static std::vector<CookedAsset> Cook(const std::filesystem::path& sourceRoot, const SourceFile& source,
                                         const CookSettings& settings, CookReport& report);
};

} // namespace reality::cooker
