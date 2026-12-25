#include <RealityRHI/RayTracing/RayTracingSupport.h>

#include <RealityCore/CVar/CVar.h>
#include <RealityRHI/Device/DeviceCaps.h>

namespace reality::rhi
{

namespace
{

core::CVar<bool> CVarEnabled("r.RayTracing.Enabled", false,
                             "Builds acceleration structures, on devices that support them.",
                             core::CVarFlags::StartupOnly);

} // namespace

bool RayTracingSupport::IsSupported(const DeviceCaps& caps) noexcept
{
    return caps.Has(DeviceFeature::AccelerationStructure) && caps.Has(DeviceFeature::RayTracingPipeline);
}

bool RayTracingSupport::IsEnabled(const DeviceCaps& caps)
{
    return IsSupported(caps) && caps.Has(DeviceFeature::RayQuery) && CVarEnabled.Get();
}

} // namespace reality::rhi
