#pragma once

namespace reality::rhi
{

struct DeviceCaps;

// Whether acceleration structures can be created on a device, and whether the engine must do it. The only place that
// decides it: whoever needs them asks here and, without them, creates nothing and uses its raster technique. It is the
// normal case on MoltenVK.
//
// CVar r.RayTracing.Enabled, StartupOnly, because buffers need a usage flag when they are created. Defaults to false:
// the structures cost memory and time, and nothing uses them until Ticket 10.3.
//
// Threads: safe from any thread.
class RayTracingSupport
{
public:
    // Requires DeviceFeature::AccelerationStructure and also RayTracingPipeline, even to trace only with ray queries:
    // the state AccelStructRead of NVRHI, which every TLAS has, puts the ray tracing stage in its barriers, and Vulkan
    // forbids it without that feature (VUID-VkBufferMemoryBarrier2-srcStageMask-07946).
    //
    // It says nothing of DeviceFeature::RayQuery: see IsEnabled.
    static bool IsSupported(const DeviceCaps& caps) noexcept;

    // Supported, with DeviceFeature::RayQuery, which is how the engine traces, and with r.RayTracing.Enabled. So whoever is
    // in a renderer with ray tracing can use ray queries, in compute shaders, without asking anything else.
    static bool IsEnabled(const DeviceCaps& caps);
};

} // namespace reality::rhi
