#pragma once

#include <RealityCore/Math/Glm.h>

namespace reality::renderer
{

struct PunctualLightProxy;

// How the point and spot lights, and their shadows, fade out by the distance from the camera to their center. Each light has
// its two limits, PunctualLightProxy::maxDistance and maxShadowDistance, and the CVars have others for all of them. The lowest
// one counts, and 0 is no limit:
// - r.Lights.MaxDistance: meters, for every light. Defaults to 0.
// - r.Shadows.Local.MaxDistance: meters, for the shadow of every light. Defaults to 0.
// - r.Lights.DistanceFade: the last part of the distance, as a fraction, in which both fade. Defaults to 0.2, limited to
//   [0.01, 1]: there is always a fade, so nothing appears nor disappears at once.
//
// Only where the camera is counts, and not where it looks: turning it changes nothing. A light whose shadow ends before the light
// does goes through the walls from there on: that is for lights that are small on the screen.
// The same idea as MaxDrawDistance and MaxDistanceFadeRange of the lights of Unreal.
struct PunctualLightDistance
{
    float maxDistance = 0.0f;
    float maxShadowDistance = 0.0f;
    float fade = 0.2f;

    bool operator==(const PunctualLightDistance&) const = default;

    // From 1 to 0, smooth. camera: world space.
    float GetLightFade(const PunctualLightProxy& light, const glm::dvec3& camera) const noexcept;
    float GetShadowFade(const PunctualLightProxy& light, const glm::dvec3& camera) const noexcept;

    static PunctualLightDistance FromCVars();
};

} // namespace reality::renderer
