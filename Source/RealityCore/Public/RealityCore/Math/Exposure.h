#pragma once

namespace reality::core
{

// Photometric exposure, exactly as Google Filament. EV100 is the exposure value for ISO 100.
//
// In Core because both the cameras (RealityEngine) and the automatic exposure (RealityRenderer) need it.
//
// Source: Filament, filament/src/Exposure.cpp (Apache 2.0), and "Physically Based Rendering in Filament",
// section "Physically based camera". The meter constants are K = 12.5 for luminance and C = 250 for illuminance;
// the factor 1.2 is 78 / (100 * q), with q = 0.65, of the saturation-based sensitivity (ISO 12232).
//
// Every argument must be positive, except EV100. They are not clamped here. Safe from any thread.
class Exposure
{
public:
    Exposure() = delete;

    // EV100 = log2(N^2 / t * 100 / S)
    // aperture N: f-stops. shutterSpeed t: seconds. sensitivity S: ISO.
    static float ComputeEv100(float aperture, float shutterSpeed, float sensitivity) noexcept;

    // EV100 = log2(L * 100 / 12.5). L: average luminance of the scene, cd/m2.
    static float Ev100FromLuminance(float luminance) noexcept;

    // EV100 = log2(E * 100 / 250). E: lux.
    static float Ev100FromIlluminance(float illuminance) noexcept;

    // 1 / (1.2 * 2^EV100): what luminance is multiplied by so that 1 is the one that saturates the sensor.
    static float ToExposure(float ev100) noexcept;

    // 2^(EV100 - 3), cd/m2. Inverse of Ev100FromLuminance.
    static float ToLuminance(float ev100) noexcept;

    // 2.5 * 2^EV100, lux. Inverse of Ev100FromIlluminance.
    static float ToIlluminance(float ev100) noexcept;
};

} // namespace reality::core
