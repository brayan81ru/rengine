#include "ForwardPlus/PunctualLightDistance.h"

#include <RealityCore/CVar/CVar.h>
#include <RealityRenderer/Scene/PunctualLightProxy.h>

#include <algorithm>

namespace reality::renderer
{
namespace
{

constexpr PunctualLightDistance kDefaults;

core::CVar<float> CVarMaxDistance("r.Lights.MaxDistance", kDefaults.maxDistance,
                                  "Meters from the camera at which every point and spot light ends, besides the limit of "
                                  "each one. 0: no limit.", core::CVarFlags::None, {.m_min = 0, .m_unit = "m"});
core::CVar<float> CVarMaxShadowDistance("r.Shadows.Local.MaxDistance", kDefaults.maxShadowDistance,
                                        "Meters from the camera at which the shadow of every point and spot light ends, "
                                        "besides the limit of each one. 0: no limit.",
                                        core::CVarFlags::None, {.m_min = 0, .m_unit = "m"});
core::CVar<float> CVarFade("r.Lights.DistanceFade", kDefaults.fade,
                           "Fraction of the distance of a light, and of the one of its shadow, in which they fade, from "
                           "0.01 to 1.", core::CVarFlags::None, {.m_min = 0.01, .m_max = 1});

// The lowest of two limits, where 0, negative and NaN are none.
float GetLimit(float a, float b) noexcept
{
    if (!(a > 0.0f))
    {
        return b > 0.0f ? b : 0.0f;
    }
    return b > 0.0f ? std::min(a, b) : a;
}

float GetFade(float limit, float fade, const PunctualLightProxy& light, const glm::dvec3& camera) noexcept
{
    if (limit <= 0.0f)
    {
        return 1.0f;
    }
    const float distance = static_cast<float>(glm::length(light.position - camera));
    const float t = std::clamp((limit - distance) / (limit * fade), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

} // namespace

float PunctualLightDistance::GetLightFade(const PunctualLightProxy& light, const glm::dvec3& camera) const noexcept
{
    return GetFade(GetLimit(light.maxDistance, maxDistance), fade, light, camera);
}

float PunctualLightDistance::GetShadowFade(const PunctualLightProxy& light, const glm::dvec3& camera) const noexcept
{
    return GetFade(GetLimit(light.maxShadowDistance, maxShadowDistance), fade, light, camera);
}

PunctualLightDistance PunctualLightDistance::FromCVars()
{
    PunctualLightDistance distance;
    distance.maxDistance = std::max(0.0f, CVarMaxDistance.Get()); // NaN is 0.
    distance.maxShadowDistance = std::max(0.0f, CVarMaxShadowDistance.Get());
    distance.fade = std::min(std::max(0.01f, CVarFade.Get()), 1.0f);
    return distance;
}

} // namespace reality::renderer
