#pragma once

#include "../SceneEntities.h"
#include "VillageMover.h"

#include <vector>

namespace reality::sandbox
{

// What VillageBuilder made that changes later.
struct VillageEntities
{
    SceneEntities scene; // Only the camera, the Sun and the sky.
    std::vector<VillageMover> movers;
};

} // namespace reality::sandbox
