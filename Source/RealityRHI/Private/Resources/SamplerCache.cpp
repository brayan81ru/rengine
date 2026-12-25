#include <RealityRHI/Resources/SamplerCache.h>

#include "RhiLogCategories.h"

#include <RealityCore/CVar/CVar.h>
#include <RealityCore/Log/Log.h>
#include <RealityRHI/Device/Device.h>
#include <RealityRHI/Device/DeviceCaps.h>

#include <algorithm>
#include <cstdint>
#include <exception>

namespace reality::rhi
{

namespace
{

constexpr std::int32_t kMaxAnisotropy = 16;

core::CVar<std::int32_t> CVarMaxAnisotropy("r.Textures.MaxAnisotropy", kMaxAnisotropy,
                                           "Upper limit of the anisotropy of any sampler, 1 (off) to 16.",
                                           core::CVarFlags::None, {.m_min = 1, .m_max = 16});

bool IsSame(const nvrhi::SamplerDesc& a, const nvrhi::SamplerDesc& b) noexcept
{
    return a.borderColor == b.borderColor && a.maxAnisotropy == b.maxAnisotropy && a.mipBias == b.mipBias &&
           a.minFilter == b.minFilter && a.magFilter == b.magFilter && a.mipFilter == b.mipFilter &&
           a.addressU == b.addressU && a.addressV == b.addressV && a.addressW == b.addressW &&
           a.reductionType == b.reductionType;
}

} // namespace

SamplerCache::SamplerCache(Device& device)
    : m_device(device)
{
}

nvrhi::SamplerHandle SamplerCache::Get(const nvrhi::SamplerDesc& desc)
{
    const auto maxAnisotropy =
        static_cast<float>(std::clamp(CVarMaxAnisotropy.Get(), 1, kMaxAnisotropy));
    const std::optional<nvrhi::SamplerDesc> adapted = Adapt(desc, m_device.GetCaps(), maxAnisotropy);
    if (!adapted)
    {
        return nullptr;
    }

    const std::scoped_lock lock(m_mutex);
    for (const nvrhi::SamplerHandle& sampler : m_samplers)
    {
        if (IsSame(sampler->getDesc(), *adapted))
        {
            return sampler;
        }
    }
    try
    {
        nvrhi::SamplerHandle sampler = m_device.GetNvrhi().createSampler(*adapted);
        if (!sampler)
        {
            REALITY_LOG(LogRHI, Error, "Creating a sampler failed");
            return nullptr;
        }
        m_samplers.push_back(sampler);
        return sampler;
    }
    catch (const std::exception& error)
    {
        REALITY_LOG(LogRHI, Error, "Creating a sampler failed: {}", error.what());
        return nullptr;
    }
}

std::optional<nvrhi::SamplerDesc> SamplerCache::Adapt(const nvrhi::SamplerDesc& desc, const DeviceCaps& caps,
                                                      float maxAnisotropy) noexcept
{
    using nvrhi::SamplerAddressMode;
    using nvrhi::SamplerReductionType;

    if (desc.reductionType == SamplerReductionType::Comparison && !caps.portability.mutableComparisonSamplers)
    {
        return std::nullopt;
    }
    if ((desc.reductionType == SamplerReductionType::Minimum ||
         desc.reductionType == SamplerReductionType::Maximum) &&
        !caps.Has(DeviceFeature::SamplerMinMax))
    {
        return std::nullopt;
    }

    bool usesBorder = false;
    for (const SamplerAddressMode mode : {desc.addressU, desc.addressV, desc.addressW})
    {
        if (mode == SamplerAddressMode::MirrorOnce)
        {
            return std::nullopt;
        }
        usesBorder = usesBorder || mode == SamplerAddressMode::Border;
    }

    nvrhi::SamplerDesc result = desc;
    if (!usesBorder)
    {
        result.borderColor = nvrhi::SamplerDesc().borderColor;
    }
    else if (desc.borderColor != nvrhi::Color(0.f, 0.f, 0.f, 0.f) &&
             desc.borderColor != nvrhi::Color(0.f, 0.f, 0.f, 1.f) &&
             desc.borderColor != nvrhi::Color(1.f, 1.f, 1.f, 1.f))
    {
        return std::nullopt;
    }

    // std::max with 1 first turns a NaN into 1, before it takes part in any other comparison.
    const float requested = std::max(1.0f, desc.maxAnisotropy);
    result.maxAnisotropy =
        std::max(1.0f, std::min(requested, std::min(maxAnisotropy, caps.maxSamplerAnisotropy)));
    if (!caps.portability.samplerMipLodBias)
    {
        result.mipBias = 0.0f;
    }
    return result;
}

} // namespace reality::rhi
