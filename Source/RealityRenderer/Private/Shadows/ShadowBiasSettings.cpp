#include "Shadows/ShadowBiasSettings.h"

#include <RealityCore/CVar/CVar.h>

#include <algorithm>

namespace reality::renderer
{
namespace
{

core::CVar<float> CVarDepth("r.Shadows.Bias.Depth", ShadowBiasSettings{}.depth,
                            "Bias of the shadows towards the light, texels, from 0 to 8.",
                            core::CVarFlags::None, {.m_min = 0, .m_max = 8, .m_unit = "texels"});
core::CVar<float> CVarSlope("r.Shadows.Bias.Slope", ShadowBiasSettings{}.slope,
                            "Bias of the shadows towards the light, texels for each unit of slope, from 0 to 8.",
                            core::CVarFlags::None, {.m_min = 0, .m_max = 8, .m_unit = "texels"});
core::CVar<float> CVarNormal("r.Shadows.Bias.Normal", ShadowBiasSettings{}.normal,
                             "Bias of the shadows along the normal, texels, from 0 to 8.",
                             core::CVarFlags::None, {.m_min = 0, .m_max = 8, .m_unit = "texels"});
core::CVar<float> CVarMaxSlope("r.Shadows.Bias.MaxSlope", ShadowBiasSettings{}.maxSlope,
                               "Largest slope that the shadows correct, from 1 to 64.",
                               core::CVarFlags::None, {.m_min = 1, .m_max = 64});
core::CVar<float> CVarGrazingCosine("r.Shadows.Bias.GrazingCosine", ShadowBiasSettings{}.grazingCosine,
                                    "Cosine between the normal and the light under which the shadow fades to complete, "
                                    "from 0.001 to 0.5.", core::CVarFlags::None, {.m_min = 0.001, .m_max = 0.5});

// NaN is the minimum.
float Limit(float value, float low, float high) noexcept
{
    return std::min(std::max(low, value), high);
}

} // namespace

ShadowBiasSettings ShadowBiasSettings::FromCVars()
{
    ShadowBiasSettings settings;
    settings.depth = Limit(CVarDepth.Get(), 0.0f, 8.0f);
    settings.slope = Limit(CVarSlope.Get(), 0.0f, 8.0f);
    settings.normal = Limit(CVarNormal.Get(), 0.0f, 8.0f);
    settings.maxSlope = Limit(CVarMaxSlope.Get(), 1.0f, 64.0f);
    settings.grazingCosine = Limit(CVarGrazingCosine.Get(), 0.001f, 0.5f);
    return settings;
}

} // namespace reality::renderer
