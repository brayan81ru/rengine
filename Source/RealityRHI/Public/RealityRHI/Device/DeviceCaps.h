#pragma once

#include <RealityRHI/Device/DeviceFeatureSet.h>
#include <RealityRHI/Device/GpuInfo.h>
#include <RealityRHI/Device/PortabilityCaps.h>

#include <cstdint>

namespace reality::rhi
{

// Capabilities of a Device. They do not change during its life, so any thread may read or copy them.
// Not called DeviceCapabilities because <windows.h> defines a macro with that name.
struct DeviceCaps
{
    GpuInfo gpu;

    // The features enabled on the device, not everything the GPU supports.
    DeviceFeatureSet features;

    std::uint32_t maxTextureSize2D = 0; // Texels per side.
    float maxSamplerAnisotropy = 1.0f;

    // Descriptors of each type that one shader stage can access through bindless tables.
    std::uint32_t maxBindlessTextures = 0;
    std::uint32_t maxBindlessBuffers = 0; // Structured and raw buffers.

    // Vulkan runs on top of another API that does not cover all of it, such as MoltenVK on Metal.
    // Only informative: what to check before using something is portability.
    bool isPortabilitySubset = false;

    // What such an implementation lacks, after enabling all it offers. Nothing on the others.
    PortabilityCaps portability;

    bool Has(DeviceFeature feature) const noexcept { return features.Has(feature); }
};

} // namespace reality::rhi
