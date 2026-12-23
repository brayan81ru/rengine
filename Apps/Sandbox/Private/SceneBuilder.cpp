#include "SceneBuilder.h"

#include <RealityCore/CVar/CVar.h>
#include <RealityCore/Formats/AssetId.h>
#include <RealityEngine/Camera/CameraComponent.h>
#include <RealityEngine/Environment/EnvironmentComponent.h>
#include <RealityEngine/Light/DirectionalLightComponent.h>
#include <RealityEngine/RenderBridge/MeshComponent.h>
#include <RealityEngine/Scene/World.h>

#include <glm/gtc/quaternion.hpp>

#include <string_view>

namespace reality::sandbox
{

namespace
{

core::CVar<float> CVarCameraHeight("sys.Sandbox.Camera.Height", 3.6f, "Initial height of the camera, meters.");
core::CVar<float> CVarCameraDistance("sys.Sandbox.Camera.Distance", 8.8f,
                                     "Initial distance of the camera to the center of the scene, meters.");
core::CVar<float> CVarCameraPitch("sys.Sandbox.Camera.Pitch", -8.0f, "Initial pitch of the camera, degrees.");

struct Prop
{
    std::string_view mesh;
    glm::dvec3 position;
    double scale;
    double yaw; // Degrees.
    std::string_view material = {}; // In place of the one of the mesh. Empty: that one.
};

// Meshes of 1 m centered on their origin, except the grid, whose origin is the middle of its bottom row.
const Prop kProps[] = {
    {"Props/MaterialGrid.rmesh", {0.0, 1.0, -2.0}, 1.0, 0.0},
    {"Props/Crate.rmesh", {-4.9, 0.6, -0.6}, 1.2, 25.0},
    {"Props/Crate.rmesh", {-4.9, 1.6, -0.6}, 0.8, 55.0},
    {"Props/Crate.rmesh", {-4.4, 0.4, 1.0}, 0.8, -10.0},
    {"Props/Crate.rmesh", {2.6, 0.3, 0.9}, 0.6, 35.0},
    {"Props/Ball.rmesh", {4.9, 0.7, -0.6}, 1.4, 0.0},
    {"Props/Ball.rmesh", {4.4, 0.35, 1.0}, 0.7, 0.0},
    {"Props/Ball.rmesh", {-2.4, 0.3, 0.9}, 0.6, 0.0},
    // Of 65536 triangles, near and far, so that the detail of its clusters is seen to change with r.Mesh.MaxErrorPixels.
    {"Props/Knot.rmesh", {0.2, 0.45, 2.2}, 1.4, 20.0},
    {"Props/Knot.rmesh", {-7.0, 1.0, -4.0}, 2.5, 60.0},
    {"Props/Knot.rmesh", {7.0, 1.0, -4.0}, 2.5, 0.0},
    {"Props/Knot.rmesh", {-3.5, 0.8, -9.5}, 2.0, 0.0},
    {"Props/Knot.rmesh", {3.5, 0.8, -9.5}, 2.0, 45.0},
    // The materials of Assets/Materials, made only of text files: a master and three of its instances,
    // to the left of the grid.
    {"Props/Ball.rmesh", {-5.9, 4.9, -2.0}, 1.0, 0.0, "Materials/Paint.rmat"},
    {"Props/Ball.rmesh", {-4.6, 4.9, -2.0}, 1.0, 0.0, "Materials/PaintBlue.rmat"},
    {"Props/Ball.rmesh", {-5.9, 3.6, -2.0}, 1.0, 0.0, "Materials/PaintWorn.rmat"},
    {"Props/Ball.rmesh", {-4.6, 3.6, -2.0}, 1.0, 0.0, "Materials/PaintGlow.rmat"}, // See SandboxMaterials.
};

// Of materials that blend: tinted panes of two sides, one behind another, and balls. They cannot be selected, because
// the outline does not see them.
const Prop kGlass[] = {
    {"Props/GlassPanes.rmesh", {-2.2, 0.0, 1.9}, 1.0, 25.0},
    {"Props/GlassBall.rmesh", {1.7, 0.6, 1.9}, 1.0, 0.0},
    {"Props/GlassBall.rmesh", {2.9, 0.4, 2.1}, 0.8, 0.0},
};

core::WorldTransform GetTransform(const Prop& prop)
{
    core::WorldTransform transform;
    transform.m_position = prop.position;
    transform.m_rotation = glm::angleAxis(glm::radians(prop.yaw), glm::dvec3(0.0, 1.0, 0.0));
    transform.m_scale = glm::dvec3(prop.scale);
    return transform;
}

engine::Entity AddEntity(engine::World& world, const core::WorldTransform& transform)
{
    const engine::Entity entity = world.Create();
    // Cannot fail: a new entity without a parent.
    static_cast<void>(world.GetTransforms().Add(entity, {.m_local = transform}));
    return entity;
}

engine::Entity AddMesh(engine::World& world, std::string_view path, const core::WorldTransform& transform,
                       std::string_view material = {})
{
    const engine::Entity entity = AddEntity(world, transform);
    engine::MeshComponent& mesh = world.GetRegistry().emplace<engine::MeshComponent>(entity);
    mesh.m_mesh = core::AssetId::FromPath(path);
    if (!material.empty())
    {
        mesh.m_materials = {core::AssetId::FromPath(material)};
    }
    return entity;
}

} // namespace

core::WorldTransform SceneBuilder::GetCameraPose()
{
    core::WorldTransform pose;
    pose.m_position = {0.0, CVarCameraHeight.Get(), CVarCameraDistance.Get()};
    pose.m_rotation = glm::angleAxis(glm::radians(static_cast<double>(CVarCameraPitch.Get())),
                                     glm::dvec3(1.0, 0.0, 0.0));
    return pose;
}

SceneEntities SceneBuilder::Build(engine::World& world)
{
    core::WorldTransform floor;
    floor.m_scale = {24.0, 1.0, 24.0};
    AddMesh(world, "Props/Floor.rmesh", floor);
    SceneEntities entities;
    for (const Prop& prop : kProps)
    {
        entities.props.push_back({AddMesh(world, prop.mesh, GetTransform(prop), prop.material), prop.mesh});
    }
    for (const Prop& prop : kGlass)
    {
        AddMesh(world, prop.mesh, GetTransform(prop));
    }

    entities.camera = AddEntity(world, GetCameraPose());
    world.GetRegistry().emplace<engine::CameraComponent>(entities.camera);
    entities.sun = AddEntity(world, {});
    world.GetRegistry().emplace<engine::DirectionalLightComponent>(entities.sun);
    entities.sky = world.Create();
    world.GetRegistry().emplace<engine::EnvironmentComponent>(entities.sky).m_skyTexture =
        core::AssetId::FromPath("Environment/Sky.dds");
    return entities;
}

} // namespace reality::sandbox
