// Adapted from Google Filament, filament/src/Exposure.cpp.
// Copyright (C) 2015 The Android Open Source Project. Licensed under the Apache License, Version 2.0:
// http://www.apache.org/licenses/LICENSE-2.0. See third_party/NOTICES.md.
#include <RealityCore/Math/Exposure.h>

#include <cmath>

namespace reality::core
{
namespace
{

// Reflected-light and incident-light meter constants, and 78 / (100 * q). See the header.
constexpr float kLuminanceMeter = 12.5f;
constexpr float kIlluminanceMeter = 250.0f;
constexpr float kSaturationFactor = 1.2f;

} // namespace

float Exposure::ComputeEv100(float aperture, float shutterSpeed, float sensitivity) noexcept
{
    return std::log2((aperture * aperture) / shutterSpeed * 100.0f / sensitivity);
}

float Exposure::Ev100FromLuminance(float luminance) noexcept
{
    return std::log2(luminance * 100.0f / kLuminanceMeter);
}

float Exposure::Ev100FromIlluminance(float illuminance) noexcept
{
    return std::log2(illuminance * 100.0f / kIlluminanceMeter);
}

float Exposure::ToExposure(float ev100) noexcept
{
    return 1.0f / (kSaturationFactor * std::exp2(ev100));
}

float Exposure::ToLuminance(float ev100) noexcept
{
    return std::exp2(ev100) * (kLuminanceMeter / 100.0f);
}

float Exposure::ToIlluminance(float ev100) noexcept
{
    return std::exp2(ev100) * (kIlluminanceMeter / 100.0f);
}

} // namespace reality::core
