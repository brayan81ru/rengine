#pragma once

#include <cstdint>

namespace reality::editor
{

// What a machine must have for a render setting to do something. See RenderCapabilities.
enum class RenderNeed : std::uint8_t
{
    None,
    MeshShaders,
    RayTracing, // rhi::RayTracingSupport::IsSupported and ray queries.
    RayTracingEnabled, // Besides, r.RayTracing.Enabled in this run.
    Anisotropy,
    Count,
};

} // namespace reality::editor
