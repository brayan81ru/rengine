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

// Every sampler that a material can ask for, in an array of the shaders: materials keep an index of it, see
// MaterialData::samplers. Bindless tables do not accept samplers, see rhi::BindlessTables.
//
// Ownership: MeshBindings. Threads: the Render Thread; GetIndex is safe from any thread.
class MaterialSamplers
{
public:
    static constexpr std::uint32_t kAddressModeCount = 3;
    static constexpr std::uint32_t kFilterCount = 2;
    static constexpr std::uint32_t kCount = kFilterCount * kAddressModeCount * kAddressModeCount;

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
    std::array<nvrhi::SamplerHandle, kCount> m_samplers; // By index.
};

} // namespace reality::renderer
