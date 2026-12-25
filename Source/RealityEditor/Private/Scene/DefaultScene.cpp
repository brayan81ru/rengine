#include <RealityEditor/Scene/DefaultScene.h>

#include <RealityCore/CVar/CVar.h>
#include <RealityCore/Formats/AssetId.h>
#include <RealityCore/Math/WorldTransform.h>
#include <RealityEngine/Camera/CameraComponent.h>
#include <RealityEngine/Environment/EnvironmentComponent.h>
#include <RealityEngine/Light/DirectionalLightComponent.h>
#include <RealityEngine/RenderBridge/MeshComponent.h>
#include <RealityEngine/Scene/NameComponent.h>
#include <RealityEngine/Scene/World.h>

#include <glm/gtc/quaternion.hpp>

#include <string>

namespace reality::editor
{
namespace
{

core::CVar<std::string> CVarFloor("sys.Editor.DefaultScene.Floor", "",
                                  "Mesh of 1 m of the floor of a new scene, scaled up. Empty: without floor.");
core::CVar<std::string> CVarObject("sys.Editor.DefaultScene.Object", "",
                                   "Mesh of 1 m, centered, in the middle of a new scene. Empty: without it.");
core::CVar<std::string> CVarSky("sys.Editor.DefaultScene.Sky", "Engine/Sky/DefaultSky.dds",
                                "Sky texture of a new scene, that of the engine by default. Empty: a sky of a single color.");
core::CVar<float> CVarSkyIntensity("sys.Editor.DefaultScene.SkyIntensity", 9000.0f,
                                   "Luminance of a texel of value 1 of the sky of a new scene, cd/m2.");

// The content of a new scene: it is data of the scene, which the user then edits.
constexpr double kFloorScale = 400.0;
constexpr glm::dvec3 kCameraPosition(0.0, 1.8, 5.0);
constexpr double kCameraPitch = -12.0;
constexpr double kSunAzimuth = -50.0;
constexpr double kSunElevation = 40.0;

glm::dquat Rotation(double yaw, double pitch)
{
    return glm::angleAxis(glm::radians(yaw), glm::dvec3(0.0, 1.0, 0.0))
        * glm::angleAxis(glm::radians(pitch), glm::dvec3(1.0, 0.0, 0.0));
}

engine::Entity Create(engine::World& world, const char* name)
{
    const engine::Entity entity = world.Create();
    world.GetRegistry().emplace<engine::NameComponent>(entity, name);
    return entity;
}

engine::Entity Add(engine::World& world, const char* name, const core::WorldTransform& local)
{
    const engine::Entity entity = Create(world, name);
    // Cannot fail: a new entity without parent.
    static_cast<void>(world.GetTransforms().Add(entity, {.m_local = local}));
    return entity;
}

void AddMesh(engine::World& world, const char* name, const std::string& mesh, const core::WorldTransform& local)
{
    if (!mesh.empty())
    {
        world.GetRegistry().emplace<engine::MeshComponent>(Add(world, name, local)).m_mesh = core::AssetId::FromPath(mesh);
    }
}

} // namespace

void DefaultScene::Populate(engine::World& world)
{
    core::WorldTransform camera;
    camera.m_position = kCameraPosition;
    camera.m_rotation = Rotation(0.0, kCameraPitch);
    world.GetRegistry().emplace<engine::CameraComponent>(Add(world, "Camera", camera));

    // The light travels along the -Z of its entity.
    core::WorldTransform sun;
    sun.m_position = {0.0, 4.0, 0.0};
    sun.m_rotation = Rotation(kSunAzimuth, -kSunElevation);
    world.GetRegistry().emplace<engine::DirectionalLightComponent>(Add(world, "Sun", sun));

    auto& sky = world.GetRegistry().emplace<engine::EnvironmentComponent>(Create(world, "Sky"));
    if (const std::string texture = CVarSky.Get(); !texture.empty())
    {
        sky.m_skyTexture = core::AssetId::FromPath(texture);
    }
    sky.m_skyIntensity = CVarSkyIntensity.Get();

    core::WorldTransform floor;
    floor.m_scale = {kFloorScale, 1.0, kFloorScale};
    AddMesh(world, "Floor", CVarFloor.Get(), floor);
    core::WorldTransform object;
    object.m_position = {0.0, 0.5, 0.0};
    AddMesh(world, "Object", CVarObject.Get(), object);
    world.GetTransforms().Update();
}

} // namespace reality::editor
