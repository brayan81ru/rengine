#pragma once

#include <RealityCore/Formats/MaterialAddressMode.h>
#include <RealityCore/Formats/MaterialFilter.h>

#include <nvrhi/nvrhi.h>

#include <array>
#include <cstdint>

namespace reality::rhi
{
class SamplerCache;
}

namespace reality::renderer
{

// Everything that a material can ask of a sampler, as an index that materials keep, see MaterialTextureReference, and the
// samplers that the shaders need for it, in an array. Bindless tables do not accept samplers, see rhi::BindlessTables.
//
// Vulkan only guarantees 16 samplers for each stage (maxPerStageDescriptorSamplers), and that is what MoltenVK has, so
// there is not one for each index: an index below kNearestSampler is the one of its sampler, and all the others use
// kNearestSampler. The shader applies their address modes to the coordinates, which without filtering between texels
// gives the same texel. See SampleMaterialTexture in Shaders/Scene/SceneBindings.hlsli.
//
// Ownership: SceneBindings. Threads: the Render Thread; GetIndex is safe from any thread.
class MaterialSamplers
{
public:
    static constexpr std::uint32_t kAddressModeCount = 3;
    static constexpr std::uint32_t kFilterCount = 2;
    static constexpr std::uint32_t kIndexCount = kFilterCount * kAddressModeCount * kAddressModeCount;

    static constexpr std::uint32_t kNearestSampler = kAddressModeCount * kAddressModeCount;
    static constexpr std::uint32_t kCount = kNearestSampler + 1; // Samplers.

    // filter * 9 + addressV * 3 + addressU. The arguments are already validated, see core::MaterialView.
    static constexpr std::uint32_t GetIndex(core::MaterialAddressMode addressU, core::MaterialAddressMode addressV,
                                            core::MaterialFilter filter) noexcept
    {
        return (static_cast<std::uint32_t>(filter) * kAddressModeCount + static_cast<std::uint32_t>(addressV))
                   * kAddressModeCount
            + static_cast<std::uint32_t>(addressU);
    }

    // The linear ones ask for the best anisotropy allowed. false, with the reason logged, if one could not be created.
    bool Create(rhi::SamplerCache& cache);

    const std::array<nvrhi::SamplerHandle, kCount>& GetAll() const noexcept { return m_samplers; }

private:
    std::array<nvrhi::SamplerHandle, kCount> m_samplers;
};

} // namespace reality::renderer
