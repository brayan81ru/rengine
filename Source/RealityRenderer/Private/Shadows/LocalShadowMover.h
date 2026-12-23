#pragma once

#include <RealityCore/Math/Aabb.h>

#include <cstdint>

namespace reality::renderer
{

// An object with GpuInstanceData::kFlagMovableCaster, for LocalShadowCache.
struct LocalShadowMover
{
    core::Aabb bounds; // Relative to the camera.
    std::uint32_t slot = 0; // Of GpuScene: which one it is.
    bool hasMoved = true; // GpuScene::GetMovedProxies. false: it is as in the last frame.
};

} // namespace reality::renderer
