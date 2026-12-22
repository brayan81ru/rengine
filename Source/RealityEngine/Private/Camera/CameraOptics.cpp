// Adapted from Google Filament, filament/src/details/Camera.cpp.
// Copyright (C) 2015 The Android Open Source Project. Licensed under the Apache License, Version 2.0:
// http://www.apache.org/licenses/LICENSE-2.0. See third_party/NOTICES.md.
#include <RealityEngine/Camera/CameraOptics.h>

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Math/Exposure.h>
#include <RealityEngine/Camera/CameraComponent.h>

#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>
#include <limits>

namespace reality::engine
{
namespace
{

constexpr float kMaxFloat = std::numeric_limits<float>::max();

float Clamp(float value, float min, float max) noexcept
{
    return std::isfinite(value) ? std::clamp(value, min, max) : min;
}

// Narrows a value that is not negative without overflowing.
float ToFiniteFloat(double value) noexcept
{
    return static_cast<float>(std::min(value, static_cast<double>(kMaxFloat)));
}

double GetClampedFocalLength(const CameraComponent& camera) noexcept
{
    return static_cast<double>(Clamp(camera.m_focalLength, CameraOptics::kMinFocalLength, kMaxFloat));
}

double GetClampedSensorHeight(const CameraComponent& camera) noexcept
{
    return static_cast<double>(Clamp(camera.m_sensorHeight, CameraOptics::kMinSensorHeight, kMaxFloat));
}

} // namespace

float CameraOptics::GetEv100(const CameraComponent& camera) noexcept
{
    return core::Exposure::ComputeEv100(Clamp(camera.m_aperture, kMinAperture, kMaxAperture),
                                        Clamp(camera.m_shutterSpeed, kMinShutterSpeed, kMaxShutterSpeed),
                                        Clamp(camera.m_sensitivity, kMinSensitivity, kMaxSensitivity));
}

float CameraOptics::GetVerticalFov(const CameraComponent& camera) noexcept
{
    return static_cast<float>(
        2.0 * std::atan(GetClampedSensorHeight(camera) / (2.0 * GetClampedFocalLength(camera))));
}

float CameraOptics::FocalLengthFromFov(float fov, float sensorHeight) noexcept
{
    const bool isValid = fov > 0.0f && fov < glm::pi<float>();
    REALITY_ASSERT(isValid);
    if (!isValid)
    {
        return kMinFocalLength;
    }
    const double height = static_cast<double>(Clamp(sensorHeight, kMinSensorHeight, kMaxFloat));
    return ToFiniteFloat(height / (2.0 * std::tan(static_cast<double>(fov) * 0.5)));
}

float CameraOptics::GetNearPlane(const CameraComponent& camera) noexcept
{
    return Clamp(camera.m_nearPlane, kMinNearPlane, kMaxFloat);
}

glm::mat4 CameraOptics::MakeProjection(const CameraComponent& camera, float aspect) noexcept
{
    const bool isValid = std::isfinite(aspect) && aspect > 0.0f;
    REALITY_ASSERT(isValid);
    const double focal = 2.0 * GetClampedFocalLength(camera) / GetClampedSensorHeight(camera);

    glm::mat4 projection(0.0f);
    projection[0][0] = ToFiniteFloat(focal / static_cast<double>(isValid ? aspect : 1.0f));
    projection[1][1] = ToFiniteFloat(focal);
    projection[2][3] = -1.0f;
    projection[3][2] = GetNearPlane(camera);
    return projection;
}

} // namespace reality::engine
