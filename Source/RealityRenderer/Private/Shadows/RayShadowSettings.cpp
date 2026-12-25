#include "Shadows/RayShadowSettings.h"

#include <RealityCore/CVar/CVar.h>

#include <algorithm>

namespace reality::renderer
{
namespace
{

constexpr RayShadowSettings kDefaults;

core::CVar<bool> CVarEnabled("r.Shadows.RayTraced", kDefaults.isEnabled,
                             "Traces the shadow of the Sun with rays. It needs r.RayTracing.Enabled.");
core::CVar<std::int32_t> CVarMaxHistory("r.Shadows.RayTraced.MaxHistory", kDefaults.maxHistory,
                                        "Frames that the traced shadows mix.",
                                        core::CVarFlags::None, {.m_min = 1, .m_max = 255, .m_unit = "frames"});
core::CVar<float> CVarMaxFilterRadius("r.Shadows.RayTraced.MaxFilterRadius", kDefaults.maxFilterRadius,
                                      "Widest blur of the traced shadows, in pixels.",
                                      core::CVarFlags::None, {.m_min = 1, .m_max = 64, .m_unit = "px"});
core::CVar<float> CVarHistoryClamp("r.Shadows.RayTraced.HistoryClamp", kDefaults.historyClamp,
                                   "How far the kept shadow may be from the rays of this frame, in deviations.",
                                   core::CVarFlags::None, {.m_min = 0});

} // namespace

RayShadowSettings RayShadowSettings::FromCVars() noexcept
{
    RayShadowSettings settings;
    settings.isEnabled = CVarEnabled.Get();
    settings.maxHistory = std::clamp(CVarMaxHistory.Get(), 1, 255);
    settings.maxFilterRadius = std::clamp(CVarMaxFilterRadius.Get(), 1.0f, 64.0f);
    settings.historyClamp = std::max(CVarHistoryClamp.Get(), 0.0f);
    return settings;
}

} // namespace reality::renderer
