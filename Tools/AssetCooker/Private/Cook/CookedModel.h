#pragma once

#include <Cook/PendingMaterial.h>
#include <Output/CookedAsset.h>

#include <vector>

namespace reality::cooker
{

struct CookedModel
{
    CookedAsset mesh;
    std::vector<PendingMaterial> materials;
};

} // namespace reality::cooker
