#include "../Gpu/ScopedCVar.h"

#include <RealityRHI/Device/DeviceCaps.h>
#include <RealityRHI/RayTracing/RayTracingSupport.h>

#include <doctest/doctest.h>

using namespace reality::rhi;

namespace
{

DeviceCaps CapsWith(std::initializer_list<DeviceFeature> features)
{
    DeviceCaps caps;
    for (const DeviceFeature feature : features)
    {
        caps.features.Add(feature);
    }
    return caps;
}

} // namespace

TEST_CASE("Ray tracing needs acceleration structures and the ray tracing pipeline")
{
    using enum DeviceFeature;
    CHECK_FALSE(RayTracingSupport::IsSupported(CapsWith({})));
    CHECK_FALSE(RayTracingSupport::IsSupported(CapsWith({AccelerationStructure})));
    CHECK_FALSE(RayTracingSupport::IsSupported(CapsWith({AccelerationStructure, RayQuery})));
    CHECK(RayTracingSupport::IsSupported(CapsWith({AccelerationStructure, RayTracingPipeline})));
    CHECK(RayTracingSupport::IsSupported(CapsWith({AccelerationStructure, RayQuery, RayTracingPipeline})));
}

TEST_CASE("Ray tracing is off unless r.RayTracing.Enabled, and never on without support")
{
    const DeviceCaps supported =
        CapsWith({DeviceFeature::AccelerationStructure, DeviceFeature::RayQuery, DeviceFeature::RayTracingPipeline});
    CHECK_FALSE(RayTracingSupport::IsEnabled(supported));

    const ScopedCVar enabled("r.RayTracing.Enabled", true);
    CHECK(RayTracingSupport::IsEnabled(supported));
    CHECK_FALSE(RayTracingSupport::IsEnabled(CapsWith({})));
    // Supported, but the engine traces with ray queries.
    CHECK_FALSE(RayTracingSupport::IsEnabled(
        CapsWith({DeviceFeature::AccelerationStructure, DeviceFeature::RayTracingPipeline})));
}
