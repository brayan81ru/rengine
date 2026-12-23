#include "SceneSettings.h"

#include <RealityCore/CVar/CVar.h>
#include <RealityEngine/Camera/CameraComponent.h>
#include <RealityEngine/Environment/EnvironmentComponent.h>
#include <RealityEngine/Light/DirectionalLightComponent.h>
#include <RealityEngine/Scene/World.h>

#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <cmath>

namespace reality::sandbox
{

namespace
{

core::CVar<bool> CVarNight("sys.Sandbox.Night", false, "Whether it is night in the scene.");
core::CVar<float> CVarSunIlluminance("sys.Sandbox.Sun.Illuminance", 100000.0f, "Illuminance of the Sun, lux.");
core::CVar<float> CVarSunAzimuth("sys.Sandbox.Sun.Azimuth", -35.0f, "Azimuth of the Sun, degrees.");
core::CVar<float> CVarSunElevation("sys.Sandbox.Sun.Elevation", 42.0f, "Elevation of the Sun, degrees.");
core::CVar<float> CVarSkyIntensity("sys.Sandbox.Sky.Intensity", 9000.0f,
                                   "Luminance of a texel of value 1 of the sky, cd/m2.");
core::CVar<float> CVarAperture("sys.Sandbox.Camera.Aperture", 16.0f, "Aperture of the camera, f-stops.");
core::CVar<float> CVarShutterSpeed("sys.Sandbox.Camera.ShutterSpeed", 125.0f,
                                   "Shutter speed of the camera, as 1/s.");
core::CVar<float> CVarSensitivity("sys.Sandbox.Camera.Sensitivity", 100.0f, "Sensitivity of the camera, ISO.");
core::CVar<float> CVarNightSunIlluminance("sys.Sandbox.Night.Sun.Illuminance", 8.0f,
                                          "Illuminance at night in place of the Sun, lux.");
core::CVar<float> CVarNightSkyIntensity("sys.Sandbox.Night.Sky.Intensity", 2.0f,
                                        "Luminance at night of a texel of value 1 of the sky, cd/m2.");
core::CVar<float> CVarNightAperture("sys.Sandbox.Night.Camera.Aperture", 2.0f,
                                    "Aperture of the camera at night, f-stops.");
core::CVar<float> CVarNightShutterSpeed("sys.Sandbox.Night.Camera.ShutterSpeed", 60.0f,
                                        "Shutter speed of the camera at night, as 1/s.");
core::CVar<float> CVarNightSensitivity("sys.Sandbox.Night.Camera.Sensitivity", 800.0f,
                                       "Sensitivity of the camera at night, ISO.");

} // namespace

void SceneSettings::Apply(engine::World& world, const SceneEntities& entities)
{
    engine::Registry& registry = world.GetRegistry();
    const bool isNight = CVarNight.Get();

    auto& camera = registry.get<engine::CameraComponent>(entities.camera);
    camera.m_aperture = isNight ? CVarNightAperture.Get() : CVarAperture.Get();
    const float shutterSpeed = isNight ? CVarNightShutterSpeed.Get() : CVarShutterSpeed.Get();
    camera.m_shutterSpeed = 1.0f / std::max(shutterSpeed, 0.001f);
    camera.m_sensitivity = isNight ? CVarNightSensitivity.Get() : CVarSensitivity.Get();

    registry.get<engine::DirectionalLightComponent>(entities.sun).m_illuminance =
        isNight ? CVarNightSunIlluminance.Get() : CVarSunIlluminance.Get();
    // The light travels along the -Z of its entity, away from the Sun.
    core::WorldTransform sun;
    sun.m_rotation = glm::angleAxis(glm::radians(static_cast<double>(CVarSunAzimuth.Get())),
                                    glm::dvec3(0.0, 1.0, 0.0))
        * glm::angleAxis(glm::radians(-static_cast<double>(CVarSunElevation.Get())), glm::dvec3(1.0, 0.0, 0.0));
    // It only fails under a parent, which the Sun does not have. An unchanged pose costs one update.
    static_cast<void>(world.GetTransforms().SetLocal(entities.sun, sun));

    registry.get<engine::EnvironmentComponent>(entities.sky).m_skyIntensity =
        isNight ? CVarNightSkyIntensity.Get() : CVarSkyIntensity.Get();
}

void SceneSettings::MoveSun(float azimuth, float elevation)
{
    if (azimuth != 0.0f)
    {
        CVarSunAzimuth.Set(std::remainder(CVarSunAzimuth.Get() + azimuth, 360.0f));
    }
    if (elevation != 0.0f)
    {
        CVarSunElevation.Set(std::clamp(CVarSunElevation.Get() + elevation, -5.0f, 90.0f));
    }
}

void SceneSettings::ToggleNight()
{
    CVarNight.Set(!CVarNight.Get());
}

} // namespace reality::sandbox
