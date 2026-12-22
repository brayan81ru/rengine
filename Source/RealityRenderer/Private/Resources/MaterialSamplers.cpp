#include "Resources/MaterialSamplers.h"

#include "RendererLogCategories.h"
#include "ShaderTypes/MaterialData.h"

#include <RealityCore/Log/Log.h>
#include <RealityRHI/Resources/SamplerCache.h>

namespace reality::renderer
{
namespace
{

constexpr float kBestAnisotropy = 16.0f; // rhi::SamplerCache limits it to what is allowed.

static_assert(MaterialSamplers::kIndexCount <= (1u << MaterialData::kSamplerBits));
static_assert(static_cast<std::uint32_t>(core::MaterialFilter::Linear) == 0, "The linear ones have the first indices");

nvrhi::SamplerAddressMode ToNvrhi(core::MaterialAddressMode mode) noexcept
{
    switch (mode)
    {
    case core::MaterialAddressMode::Repeat:
        return nvrhi::SamplerAddressMode::Wrap;
    case core::MaterialAddressMode::MirroredRepeat:
        return nvrhi::SamplerAddressMode::Mirror;
    case core::MaterialAddressMode::ClampToEdge:
        break;
    }
    return nvrhi::SamplerAddressMode::Clamp;
}

} // namespace

bool MaterialSamplers::Create(rhi::SamplerCache& cache)
{
    const auto create = [&](std::uint32_t index, const nvrhi::SamplerDesc& desc) {
        m_samplers[index] = cache.Get(desc);
        return m_samplers[index] != nullptr;
    };

    bool isCreated = true;
    for (std::uint32_t v = 0; v < kAddressModeCount; ++v)
    {
        for (std::uint32_t u = 0; u < kAddressModeCount; ++u)
        {
            const auto addressU = static_cast<core::MaterialAddressMode>(u);
            const auto addressV = static_cast<core::MaterialAddressMode>(v);
            nvrhi::SamplerDesc desc;
            desc.setAllFilters(true);
            desc.setMaxAnisotropy(kBestAnisotropy);
            desc.setAddressU(ToNvrhi(addressU));
            desc.setAddressV(ToNvrhi(addressV));
            isCreated = create(GetIndex(addressU, addressV, core::MaterialFilter::Linear), desc) && isCreated;
        }
    }
    nvrhi::SamplerDesc nearest;
    nearest.setAllFilters(false);
    nearest.setAllAddressModes(nvrhi::SamplerAddressMode::Clamp);
    isCreated = create(kNearestSampler, nearest) && isCreated;
    if (!isCreated)
    {
        REALITY_LOG(LogRenderer, Error, "The samplers of the materials could not be created");
    }
    return isCreated;
}

} // namespace reality::renderer
