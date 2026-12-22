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

static_assert(MaterialSamplers::kCount <= (1u << MaterialData::kSamplerBits));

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
    for (const core::MaterialFilter filter : {core::MaterialFilter::Linear, core::MaterialFilter::Nearest})
    {
        for (std::uint32_t v = 0; v < kAddressModeCount; ++v)
        {
            for (std::uint32_t u = 0; u < kAddressModeCount; ++u)
            {
                const auto addressU = static_cast<core::MaterialAddressMode>(u);
                const auto addressV = static_cast<core::MaterialAddressMode>(v);
                const bool isLinear = filter == core::MaterialFilter::Linear;
                nvrhi::SamplerDesc desc;
                desc.setAllFilters(isLinear);
                desc.setMaxAnisotropy(isLinear ? kBestAnisotropy : 1.0f);
                desc.setAddressU(ToNvrhi(addressU));
                desc.setAddressV(ToNvrhi(addressV));
                nvrhi::SamplerHandle& sampler = m_samplers[GetIndex(addressU, addressV, filter)];
                sampler = cache.Get(desc);
                if (!sampler)
                {
                    REALITY_LOG(LogRenderer, Error, "The samplers of the materials could not be created");
                    return false;
                }
            }
        }
    }
    return true;
}

} // namespace reality::renderer
