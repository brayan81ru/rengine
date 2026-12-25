#pragma once

#include <RealityCore/Math/Glm.h>

#include <array>

namespace reality::renderer
{

// Where an instance was in the previous frame: GpuPreviousTransform of Shaders/Scene/Instance.hlsli. One per slot of
// GpuScene.
struct GpuPreviousTransform
{
    // xyz: the rows of GpuInstanceData::localToWorld of then. w: the position of then minus the one of now, subtracted in
    // double, so it is exact far from the origin and 0 for what has not moved.
    std::array<glm::vec4, 3> rows{};
};

} // namespace reality::renderer
