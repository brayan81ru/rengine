#pragma once

#include <nvrhi/nvrhi.h>

#include <mutex>
#include <optional>
#include <vector>

namespace reality::rhi
{

class Device;
struct DeviceCaps;

// Gives samplers adapted to what the device supports, and the same one for equal descriptions: devices
// limit how many can exist. NVRHI neither checks the capabilities nor shares samplers.
//
// CVar r.Textures.MaxAnisotropy, read by every Get: upper limit for the anisotropy of any sampler, from
// 1 (off) to 16. Defaults to 16. The samplers already given do not change: whoever keeps one asks for
// it again after a change.
//
// Comparison samplers of NVRHI always compare with Less: 1 where the reference is less than the texel.
// With reversed depth, the shader has to invert the result.
//
// Ownership: whoever owns the Device; one is enough.
// Lifetime: the Device must outlive it. Samplers are kept until it is destroyed, and those in use
// outlive it.
// Threads: Get is safe from any thread.
class SamplerCache
{
public:
    explicit SamplerCache(Device& device);

    SamplerCache(const SamplerCache&) = delete;
    SamplerCache& operator=(const SamplerCache&) = delete;

    // The sampler for the result of Adapt. nullptr if there is none, for the caller to use its fallback,
    // or if it could not be created, with the reason logged.
    nvrhi::SamplerHandle Get(const nvrhi::SamplerDesc& desc);

    // The closest description that the device supports, given the value of r.Textures.MaxAnisotropy:
    // - maxAnisotropy is limited by both, and is at least 1. Asking for 16 means "the best allowed".
    // - mipBias is 0 without PortabilityCaps::samplerMipLodBias. The shader must then apply the bias:
    //   whoever needs it checks that field.
    // - borderColor is the default one if no address mode uses it, to share more samplers.
    //
    // Nothing if the result would be wrong instead of only worse:
    // - Comparison without PortabilityCaps::mutableComparisonSamplers.
    // - Minimum or Maximum without DeviceFeature::SamplerMinMax.
    // - Border with a color other than transparent black, opaque black or opaque white.
    // - MirrorOnce: it needs a Vulkan feature that the engine does not enable.
    static std::optional<nvrhi::SamplerDesc> Adapt(const nvrhi::SamplerDesc& desc, const DeviceCaps& caps,
                                                   float maxAnisotropy) noexcept;

private:
    Device& m_device;
    std::mutex m_mutex;
    // Compared by ISampler::getDesc. There are only a few dozens: a linear search is enough.
    std::vector<nvrhi::SamplerHandle> m_samplers;
};

} // namespace reality::rhi
