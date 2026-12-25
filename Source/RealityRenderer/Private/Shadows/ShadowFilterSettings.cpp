#include "Shadows/ShadowFilterSettings.h"

#include "Shadows/ShadowSampleDisk.h"

#include <RealityCore/CVar/CVar.h>

#include <algorithm>

namespace reality::renderer
{
namespace
{

constexpr ShadowFilterSettings kDefaults;

core::CVar<std::int32_t> CVarFilter("r.Shadows.Filter", static_cast<std::int32_t>(kDefaults.filter),
                                    "Edges of the shadows: 0 hard, 1 PCF, the same penumbra everywhere, 2 PCSS, the "
                                    "penumbra of the size of the light.",
                                    core::CVarFlags::None, {.m_min = 0, .m_max = 2});
core::CVar<float> CVarPcfRadius("r.Shadows.PCF.Radius", kDefaults.pcfRadius,
                                "Radius of the penumbra of PCF, texels, from 0.5 to 8.",
                                core::CVarFlags::None, {.m_min = 0.5, .m_max = 8, .m_unit = "texels"});
core::CVar<std::int32_t> CVarPcfSamples("r.Shadows.PCF.Samples", static_cast<std::int32_t>(kDefaults.pcfSamples),
                                        "Samples of PCF, from 4 to 64.",
                                        core::CVarFlags::None, {.m_min = 4, .m_max = 64});
core::CVar<std::int32_t> CVarSearchSamples("r.Shadows.PCSS.SearchSamples",
                                           static_cast<std::int32_t>(kDefaults.searchSamples),
                                           "Samples of PCSS to find what casts the shadow, from 20 to 32.",
                                           core::CVarFlags::None, {.m_min = 20, .m_max = 32});
core::CVar<std::int32_t> CVarFilterSamples("r.Shadows.PCSS.FilterSamples",
                                           static_cast<std::int32_t>(kDefaults.filterSamples),
                                           "The most samples in a penumbra of PCSS, from 8 to 64.",
                                           core::CVarFlags::None, {.m_min = 8, .m_max = 64});
core::CVar<float> CVarSamplesPerTexel("r.Shadows.PCSS.SamplesPerTexel", kDefaults.samplesPerTexel,
                                      "Samples of PCSS for each texel of the radius of the penumbra, from 1 to 64.",
                                      core::CVarFlags::None, {.m_min = 1, .m_max = 64});
core::CVar<float> CVarMinRadius("r.Shadows.PCSS.MinRadius", kDefaults.minRadius,
                                "Radius of the narrowest penumbra of PCSS, texels, from 0.5 to 4.",
                                core::CVarFlags::None, {.m_min = 0.5, .m_max = 4, .m_unit = "texels"});
core::CVar<float> CVarMaxRadius("r.Shadows.PCSS.MaxRadius", kDefaults.maxRadius,
                                "Radius of the widest penumbra of PCSS in one shadow map, texels, from 4 to 28.",
                                core::CVarFlags::None, {.m_min = 4, .m_max = 28, .m_unit = "texels"});
core::CVar<bool> CVarFarLayer("r.Shadows.PCSS.FarLayer", kDefaults.isUsingFarLayer,
                              "Reads what is too far for r.Shadows.PCSS.MaxRadius from a coarser cascade.");

// NaN is the minimum.
float Limit(float value, float low, float high) noexcept
{
    return std::min(std::max(low, value), high);
}

std::uint32_t Limit(std::int32_t value, std::int32_t low, std::uint32_t high) noexcept
{
    return static_cast<std::uint32_t>(std::clamp(value, low, static_cast<std::int32_t>(high)));
}

} // namespace

float ShadowFilterSettings::GetReach() const noexcept
{
    return std::max(pcfRadius, ShadowSampleDisk::GetSearchReach(maxRadius));
}

ShadowFilterSettings ShadowFilterSettings::FromCVars()
{
    ShadowFilterSettings settings;
    settings.filter = static_cast<ShadowFilter>(
        std::clamp(CVarFilter.Get(), 0, static_cast<std::int32_t>(ShadowFilter::Count) - 1));
    settings.pcfRadius = Limit(CVarPcfRadius.Get(), 0.5f, 8.0f);
    settings.pcfSamples = Limit(CVarPcfSamples.Get(), 4, kMaxFilterSamples);
    settings.searchSamples = Limit(CVarSearchSamples.Get(), 20, kMaxSearchSamples);
    settings.filterSamples = Limit(CVarFilterSamples.Get(), 8, kMaxFilterSamples);
    settings.samplesPerTexel = Limit(CVarSamplesPerTexel.Get(), 1.0f, 64.0f);
    settings.minRadius = Limit(CVarMinRadius.Get(), 0.5f, 4.0f);
    settings.maxRadius = Limit(CVarMaxRadius.Get(), 4.0f, kMaxPenumbra);
    settings.isUsingFarLayer = CVarFarLayer.Get();
    return settings;
}

} // namespace reality::renderer
