#pragma once

#include <RealityCore/Math/Glm.h>

#include <cstddef>
#include <vector>

namespace reality::renderer
{

// What has changed in a frame of the objects with GpuInstanceData::kFlagStaticCaster, so that the cached shadow maps that
// see it are drawn again. GpuScene fills it: an object that appears, leaves, moves, or changes its mesh or its materials,
// where it was and where it is. An object that starts or stops being static counts too.
//
// Ownership: GpuScene. Valid until its next Update. Threads: the Render Thread.
struct StaticCasterChanges
{
    // World space, meters.
    struct Sphere
    {
        glm::dvec3 center{0.0};
        double radius = 0.0;
    };

    static constexpr std::size_t kMaxSpheres = 256; // With more, isEverything.

    // Every map: after GpuScene::Invalidate, a change in the materials or the clusters, or with too many spheres.
    bool isEverything = false;
    std::vector<Sphere> spheres;
};

} // namespace reality::renderer
