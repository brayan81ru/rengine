#pragma once

#include <RealityCore/Math/WorldTransform.h>

namespace reality::sandbox
{

// The way of the camera through the village: along the main street, up over the roofs with all the village in view, and down
// into the meadow and the trees. It depends only on where it is asked, so that every run sees the same.
class VillageRoute
{
public:
    VillageRoute() = delete;

    // progress: from 0, the start, to 1, the end. Clamped.
    static core::WorldTransform GetPose(double progress);
};

} // namespace reality::sandbox
