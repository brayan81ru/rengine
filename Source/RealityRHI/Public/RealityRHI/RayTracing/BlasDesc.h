#pragma once

#include <nvrhi/nvrhi.h>

#include <span>
#include <string>

namespace reality::rhi
{

// What BlasPool::Add builds.
struct BlasDesc
{
    // Not empty, and only triangles. The place of each one is what the shader gets from GeometryIndex(). Their buffers
    // must have:
    // - isAccelStructBuildInput.
    // - Automatic state tracking, see ResourceUploader: NVRHI moves them to the state of the build and back.
    //
    // Leave out rt::GeometryFlags::Opaque if whether a triangle is opaque depends on the instance, and give
    // rt::InstanceFlags::ForceOpaque to the instances that are.
    std::span<const nvrhi::rt::GeometryDesc> geometries;

    std::string debugName;

    // Its vertices will change: allows BlasPool::Refit. It uses more memory, because it is never compacted.
    bool isUpdatable = false;
};

} // namespace reality::rhi
