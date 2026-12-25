#include "Shadows/CascadeSettings.h"

#include <RealityCore/CVar/CVar.h>

#include <algorithm>
#include <bit>

namespace reality::renderer
{
namespace
{

core::CVar<bool> CVarEnabled("r.Shadows.Enabled", true, "Draws the shadows of the scene.");
core::CVar<std::int32_t> CVarCount("r.Shadows.CSM.Count", 4, "Cascades of the shadow of the Sun, from 1 to 4.",
                                   core::CVarFlags::None, {.m_min = 1, .m_max = 4});
core::CVar<std::int32_t> CVarResolution("r.Shadows.CSM.Resolution", 2048,
                                        "Texels of the side of each cascade: 1024, 2048, 4096 or 8192.",
                                        core::CVarFlags::None, {.m_min = 1024, .m_max = 8192, .m_unit = "texels"});
core::CVar<float> CVarDistance("r.Shadows.CSM.Distance", 200.0f,
                               "Meters around the camera with shadow of the Sun, from 10 to 5000.",
                               core::CVarFlags::None, {.m_min = 10, .m_max = 5000, .m_unit = "m"});
core::CVar<float> CVarFirstDistance("r.Shadows.CSM.FirstDistance", 8.0f,
                                    "Meters around the camera of the first cascade, from 1 to r.Shadows.CSM.Distance.",
                                    core::CVarFlags::None, {.m_min = 1, .m_max = 5000, .m_unit = "m"});
core::CVar<float> CVarCasterDistance("r.Shadows.CSM.CasterDistance", 500.0f,
                                     "Meters towards the Sun from which something can cast a shadow, from 10 to 10000.",
                                     core::CVarFlags::None, {.m_min = 10, .m_max = 10000, .m_unit = "m"});
core::CVar<float> CVarTransition("r.Shadows.CSM.Transition", 0.15f,
                                 "Fraction of the radius of a cascade where it blends with the next one, from 0.01 to 0.5.",
                                 core::CVarFlags::None, {.m_min = 0.01, .m_max = 0.5});
core::CVar<float> CVarMaxErrorTexels("r.Shadows.CSM.MaxErrorTexels", 0.5f,
                                     "Texels of error of the level of detail of a mesh in a shadow map, from 0.05 to 8.",
                                     core::CVarFlags::None, {.m_min = 0.05, .m_max = 8, .m_unit = "texels"});
core::CVar<bool> CVarCache("r.Shadows.Cache.Enabled", true,
                           "Keeps the shadow maps of what does not move. The image is the same.");
core::CVar<float> CVarGuard("r.Shadows.Cache.Guard", 0.125f,
                            "How far the camera moves before a cascade follows it, as a fraction of its radius, from 0.02 "
                            "to 0.5.", core::CVarFlags::None, {.m_min = 0.02, .m_max = 0.5});
core::CVar<float> CVarRefreshFraction("r.Shadows.Cache.RefreshFraction", 0.5f,
                                      "Part of the guard from which a cascade may be updated in advance, from 0 to 1.",
                                      core::CVarFlags::None, {.m_min = 0, .m_max = 1});
core::CVar<std::int32_t> CVarUpdatesPerFrame("r.Shadows.Cache.UpdatesPerFrame", 1,
                                             "Cascades that may be updated in advance in each frame, from 0 to 4.",
                                             core::CVarFlags::None, {.m_min = 0, .m_max = 4});

// NaN is the minimum.
float Limit(float value, float low, float high) noexcept
{
    return std::min(std::max(low, value), high);
}

} // namespace

CascadeSettings CascadeSettings::FromCVars(std::uint32_t maxTextureSize)
{
    CascadeSettings settings;
    settings.isEnabled = CVarEnabled.Get();
    settings.count = static_cast<std::uint32_t>(std::clamp(CVarCount.Get(), 1, static_cast<std::int32_t>(kMaxCount)));
    const std::uint32_t largest = std::clamp(maxTextureSize, kMinResolution, kMaxResolution);
    const std::uint32_t wanted = static_cast<std::uint32_t>(std::max(CVarResolution.Get(), 0));
    settings.resolution = std::bit_floor(std::clamp(wanted, kMinResolution, largest));
    settings.distance = Limit(CVarDistance.Get(), 10.0f, 5000.0f);
    settings.firstDistance = Limit(CVarFirstDistance.Get(), 1.0f, settings.distance);
    settings.casterDistance = Limit(CVarCasterDistance.Get(), 10.0f, 10000.0f);
    settings.transition = Limit(CVarTransition.Get(), 0.01f, 0.5f);
    settings.maxErrorTexels = Limit(CVarMaxErrorTexels.Get(), 0.05f, 8.0f);
    settings.isCaching = CVarCache.Get();
    settings.guard = Limit(CVarGuard.Get(), 0.02f, 0.5f);
    settings.refreshFraction = Limit(CVarRefreshFraction.Get(), 0.0f, 1.0f);
    settings.updatesPerFrame =
        static_cast<std::uint32_t>(std::clamp(CVarUpdatesPerFrame.Get(), 0, static_cast<std::int32_t>(kMaxCount)));
    return settings;
}

} // namespace reality::renderer
