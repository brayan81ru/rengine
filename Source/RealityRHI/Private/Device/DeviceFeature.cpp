#include <RealityRHI/Device/DeviceFeature.h>

#include "Device/AsciiText.h"

#include <array>

namespace reality::rhi
{

namespace
{

constexpr std::array<std::string_view, kDeviceFeatureCount> kNames{
    "AsyncComputeQueue", "CopyQueue",  "DrawIndirectCount",     "SamplerMinMax", "DepthClipDisable",
    "MeshShader",        "AccelerationStructure", "RayQuery",   "RayTracingPipeline",
};

} // namespace

std::string_view ToString(DeviceFeature feature) noexcept
{
    const auto index = static_cast<std::size_t>(feature);
    return index < kNames.size() ? kNames[index] : std::string_view{};
}

std::optional<DeviceFeature> ParseDeviceFeature(std::string_view name) noexcept
{
    for (std::size_t index = 0; index < kNames.size(); ++index)
    {
        if (AsciiText::EqualsIgnoreCase(name, kNames[index]))
        {
            return static_cast<DeviceFeature>(index);
        }
    }
    return std::nullopt;
}

} // namespace reality::rhi
