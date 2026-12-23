#pragma once

namespace reality::engine
{

struct PointLightComponent;
struct SpotLightComponent;

// What the units and the cone of the punctual lights mean, as in Filament:
// filament/src/components/LightManager.cpp, setIntensity and setSpotLightCone (Apache 2.0); "Physically Based Rendering
// in Filament", 5.2.2.
//
//   point                  I = power / (4 * pi)
//   spot, focused          I = power / (2 * pi * (1 - cos(outer)))
//   spot, not focused      I = power / pi
//   in candelas            I = intensity
//
// What is negative or not finite gives no light. Safe from any thread.
class PunctualPhotometry
{
public:
    static constexpr float kMinSpotAngle = 0.5f; // Degrees.
    static constexpr float kMaxSpotAngle = 90.0f;

    PunctualPhotometry() = delete;

    static float GetCandelas(const PointLightComponent& light) noexcept;
    static float GetCandelas(const SpotLightComponent& light) noexcept;

    // Degrees, clamped as SpotLightComponent says.
    static float GetOuterAngle(const SpotLightComponent& light) noexcept;
    static float GetInnerAngle(const SpotLightComponent& light) noexcept;
};

} // namespace reality::engine
