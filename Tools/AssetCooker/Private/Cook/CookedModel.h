#pragma once

#include <Cook/PendingMaterial.h>
#include <Output/CookedAsset.h>

#include <string>
#include <vector>

namespace reality::cooker
{

struct CookedModel
{
    CookedAsset mesh{};
    std::vector<PendingMaterial> materials{};
    std::vector<std::string> assignedMaterials{}; // Those that its .rmeta names, to be checked.
};

} // namespace reality::cooker
