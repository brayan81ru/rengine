#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

namespace reality::rhi
{

// Optional abilities of a device. Whoever uses one must check it and have the fallback given here.
// What is not listed is either required, so every Device has it, or not used by the engine.
//
// A feature is present only if the GPU supports it, r.Device.DisabledFeatures does not name it, and
// it was enabled when the device was created. The ticket that needs a new one adds it here and to
// DeviceConfig::Build.
//
// Properties of a display (HDR, VRR) belong to the swapchain, and the ones of an upscaler to its SDK.
enum class DeviceFeature : std::uint8_t
{
    // nvrhi::CommandQueue::Compute. Fallback: submit to the graphics queue.
    AsyncComputeQueue,
    // nvrhi::CommandQueue::Copy. Fallback: submit to the graphics queue.
    CopyQueue,
    // ICommandList::drawIndexedIndirectCount and its mesh variant. Fallback: draw the maximum count
    // with the unused arguments cleared to zero.
    DrawIndirectCount,
    // Samplers with minimum and maximum reduction. Fallback: gather in the shader.
    SamplerMinMax,
    // RasterState::depthClipEnable = false; NVRHI silently ignores it otherwise. Fallback: clamp the
    // depth in the vertex shader.
    DepthClipDisable,
    // Task and mesh shaders. Fallback: indexed draws.
    MeshShader,
    // BLAS and TLAS. Fallback: raster techniques.
    AccelerationStructure,
    // Inline ray tracing in any shader. Implies AccelerationStructure.
    RayQuery,
    // Ray generation, hit and miss shaders. Implies AccelerationStructure.
    RayTracingPipeline,

    Count
};

inline constexpr std::size_t kDeviceFeatureCount = static_cast<std::size_t>(DeviceFeature::Count);

// Name of the enumerator, such as "MeshShader". Empty for values out of range.
std::string_view ToString(DeviceFeature feature) noexcept;

// Inverse of ToString, ignoring ASCII case. Nothing if no feature has that name.
std::optional<DeviceFeature> ParseDeviceFeature(std::string_view name) noexcept;

} // namespace reality::rhi
