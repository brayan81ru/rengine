#include <RealityEditor/Project/RenderCapabilities.h>

#include <RealityRHI/Device/DeviceCaps.h>
#include <RealityRHI/RayTracing/RayTracingSupport.h>

namespace reality::editor
{
namespace
{

bool CanTrace(const rhi::DeviceCaps& caps) noexcept
{
    return rhi::RayTracingSupport::IsSupported(caps) && caps.Has(rhi::DeviceFeature::RayQuery);
}

constexpr const char* kNoRayTracing = "This GPU has no ray tracing: the raster techniques are used";

} // namespace

const char* RenderCapabilities::GetMissing(RenderNeed need, const rhi::DeviceCaps& caps)
{
    switch (need)
    {
    case RenderNeed::None:
    case RenderNeed::Count: return nullptr;
    case RenderNeed::MeshShaders:
        return caps.Has(rhi::DeviceFeature::MeshShader) ? nullptr
                                                        : "This GPU has no mesh shaders: indexed draws are used";
    case RenderNeed::RayTracing: return CanTrace(caps) ? nullptr : kNoRayTracing;
    case RenderNeed::RayTracingEnabled:
        if (!CanTrace(caps))
        {
            return kNoRayTracing;
        }
        return rhi::RayTracingSupport::IsEnabled(caps) ? nullptr
                                                       : "Ray tracing is off in this run: the shadow maps are used";
    case RenderNeed::Anisotropy:
        return caps.maxSamplerAnisotropy > 1.0f ? nullptr : "This GPU has no anisotropic filtering";
    }
    return nullptr;
}

} // namespace reality::editor
