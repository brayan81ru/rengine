#include <RealityRHI/Device/DeviceCaps.h>
#include <RealityRHI/Resources/SamplerCache.h>

#include <doctest/doctest.h>

#include <limits>

using namespace reality::rhi;
using nvrhi::SamplerAddressMode;
using nvrhi::SamplerDesc;
using nvrhi::SamplerReductionType;

namespace
{

DeviceCaps FullCaps()
{
    DeviceCaps caps;
    caps.maxSamplerAnisotropy = 16.0f;
    caps.features.Add(DeviceFeature::SamplerMinMax);
    return caps;
}

} // namespace

TEST_CASE("Sampler adaptation: anisotropy is limited by the device and the setting, and at least 1")
{
    DeviceCaps caps = FullCaps();
    const SamplerDesc desc = SamplerDesc().setMaxAnisotropy(16.0f);
    CHECK(SamplerCache::Adapt(desc, caps, 16.0f)->maxAnisotropy == 16.0f);
    CHECK(SamplerCache::Adapt(desc, caps, 4.0f)->maxAnisotropy == 4.0f);
    CHECK(SamplerCache::Adapt(desc, caps, 0.0f)->maxAnisotropy == 1.0f);
    caps.maxSamplerAnisotropy = 8.0f;
    CHECK(SamplerCache::Adapt(desc, caps, 16.0f)->maxAnisotropy == 8.0f);
    CHECK(SamplerCache::Adapt(SamplerDesc().setMaxAnisotropy(0.0f), caps, 16.0f)->maxAnisotropy == 1.0f);
    const float nan = std::numeric_limits<float>::quiet_NaN();
    CHECK(SamplerCache::Adapt(SamplerDesc().setMaxAnisotropy(nan), caps, 16.0f)->maxAnisotropy == 1.0f);
}

TEST_CASE("Sampler adaptation: mip bias and comparison depend on portability")
{
    DeviceCaps caps = FullCaps();
    const SamplerDesc biased = SamplerDesc().setMipBias(-1.0f);
    const SamplerDesc comparison = SamplerDesc().setReductionType(SamplerReductionType::Comparison);
    CHECK(SamplerCache::Adapt(biased, caps, 16.0f)->mipBias == -1.0f);
    CHECK(SamplerCache::Adapt(comparison, caps, 16.0f));

    caps.portability.samplerMipLodBias = false;
    caps.portability.mutableComparisonSamplers = false;
    CHECK(SamplerCache::Adapt(biased, caps, 16.0f)->mipBias == 0.0f);
    CHECK_FALSE(SamplerCache::Adapt(comparison, caps, 16.0f));
}

TEST_CASE("Sampler adaptation: minimum and maximum need the feature")
{
    DeviceCaps caps = FullCaps();
    for (const SamplerReductionType type : {SamplerReductionType::Minimum, SamplerReductionType::Maximum})
    {
        const SamplerDesc desc = SamplerDesc().setReductionType(type);
        CHECK(SamplerCache::Adapt(desc, caps, 16.0f));
        caps.features.Remove(DeviceFeature::SamplerMinMax);
        CHECK_FALSE(SamplerCache::Adapt(desc, caps, 16.0f));
        caps.features.Add(DeviceFeature::SamplerMinMax);
    }
}

TEST_CASE("Sampler adaptation: border colors")
{
    const DeviceCaps caps = FullCaps();
    const nvrhi::Color red(1.0f, 0.0f, 0.0f, 1.0f);
    // Unused: replaced by the default one.
    CHECK(SamplerCache::Adapt(SamplerDesc().setBorderColor(red), caps, 16.0f)->borderColor ==
          SamplerDesc().borderColor);

    SamplerDesc border = SamplerDesc().setAddressV(SamplerAddressMode::Border);
    for (const nvrhi::Color color : {nvrhi::Color(0.f, 0.f, 0.f, 0.f), nvrhi::Color(0.f, 0.f, 0.f, 1.f),
                                     nvrhi::Color(1.f, 1.f, 1.f, 1.f)})
    {
        border.setBorderColor(color);
        CHECK(SamplerCache::Adapt(border, caps, 16.0f)->borderColor == color);
    }
    border.setBorderColor(red);
    CHECK_FALSE(SamplerCache::Adapt(border, caps, 16.0f));
    border.setBorderColor(nvrhi::Color(1.f, 1.f, 1.f, 0.f));
    CHECK_FALSE(SamplerCache::Adapt(border, caps, 16.0f));
}

TEST_CASE("Sampler adaptation: MirrorOnce is not supported")
{
    const DeviceCaps caps = FullCaps();
    CHECK_FALSE(SamplerCache::Adapt(SamplerDesc().setAddressU(SamplerAddressMode::MirrorOnce), caps, 16.0f));
    CHECK_FALSE(SamplerCache::Adapt(SamplerDesc().setAddressV(SamplerAddressMode::MirrorOnce), caps, 16.0f));
    CHECK_FALSE(SamplerCache::Adapt(SamplerDesc().setAddressW(SamplerAddressMode::MirrorOnce), caps, 16.0f));
}
