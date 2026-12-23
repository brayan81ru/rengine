#include "SceneBuilder.h"

#include "NightSceneBuilder.h"
#include "SceneParts.h"

#include <RealityCore/CVar/CVar.h>
#include <RealityCore/Formats/AssetId.h>
#include <RealityEngine/Camera/CameraComponent.h>
#include <RealityEngine/Environment/EnvironmentComponent.h>
#include <RealityEngine/Light/DirectionalLightComponent.h>
#include <RealityEngine/Light/LightPresets.h>
#include <RealityEngine/Scene/World.h>

#include <glm/gtc/quaternion.hpp>

#include <cmath>
#include <string_view>

namespace reality::sandbox
{

namespace
{

core::CVar<float> CVarCameraHeight("sys.Sandbox.Camera.Height", 3.6f, "Initial height of the camera, meters.");
core::CVar<float> CVarCameraDistance("sys.Sandbox.Camera.Distance", 8.8f,
                                     "Initial distance of the camera to the center of the scene, meters.");
core::CVar<float> CVarCameraSide("sys.Sandbox.Camera.Side", 0.0f,
                                 "Initial place of the camera to the right of the center of the scene, meters.");
core::CVar<float> CVarCameraYaw("sys.Sandbox.Camera.Yaw", 0.0f,
                                "Initial yaw of the camera, degrees. 180: towards what is to be seen at night.");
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

using Block = SceneParts::Block;

// Boxes to look at their shadows. Each one stands where docs/architecture/shadows.md says why.
const Block kBlocks[] = {
    // Contact: a chair, and a plate of 5 mm.
    {{6.4, 0.46, 3.0}, {0.46, 0.04, 0.46}, 30.0},
    {{6.23, 0.225, 3.02}, {0.04, 0.45, 0.04}, 30.0},
    {{6.42, 0.225, 2.83}, {0.04, 0.45, 0.04}, 30.0},
    {{6.38, 0.225, 3.17}, {0.04, 0.45, 0.04}, 30.0},
    {{6.57, 0.225, 2.98}, {0.04, 0.45, 0.04}, 30.0},
    {{6.29, 0.75, 2.81}, {0.46, 0.55, 0.03}, 30.0},
    {{5.4, 0.0025, 3.4}, {0.3, 0.005, 0.2}, 15.0},
    // Penumbra: a post of 6 m, and a tower of 60 m.
    {{-9.0, 3.0, 2.5}, {0.12, 6.0, 0.12}},
    {{-34.0, 30.0, -24.0}, {7.0, 60.0, 7.0}, 20.0},
    {{-14.0, 0.5, -54.0}, {1.0, 1.0, 1.0}, 10.0},
    {{-10.0, 1.0, -57.0}, {0.3, 2.0, 0.3}},
    {{-3.0, 0.75, -66.0}, {1.5, 1.5, 1.5}, 40.0},
    {{4.0, 1.5, -72.0}, {0.2, 3.0, 0.2}},
    // Grazing angles: a ramp that the light almost does not see, and a wall nearly parallel to it.
    {{14.0, 1.2, -9.0}, {4.0, 0.2, 6.0}, -35.0, -38.0},
    {{5.5, 1.5, -15.0}, {0.25, 3.0, 7.0}, -33.0},
};

// The post of the bar that turns.
const Block kSpinnerPost{{-7.5, 0.6, 1.0}, {0.1, 1.2, 0.1}};

// A room of panels with only one side, which looks inwards, with a door towards the camera.
constexpr glm::dvec3 kRoom(-15.0, 0.0, -9.0);
constexpr double kRoomSize = 5.0;
constexpr double kRoomHeight = 3.0;
constexpr double kDoorWidth = 1.2;

// Rows of posts up to the end of the shadows.
constexpr double kRowLength = 200.0;
constexpr double kRowStep = 8.0;
constexpr double kRowDistance = 18.0;

core::WorldTransform GetTransform(const Prop& prop)
{
    return SceneParts::GetTransform({prop.position, glm::dvec3(prop.scale), prop.yaw});
}

void AddRoom(engine::World& world)
{
    // center: from the middle of the floor. yaw: of the side that is seen, 0 is +Z.
    const auto add = [&](const glm::dvec3& center, const glm::dvec2& size, double yaw) {
        SceneParts::AddMesh(world, "Props/Panel.rmesh", SceneParts::GetTransform(Block{kRoom + center, {size, 1.0}, yaw}));
    };
    constexpr double kHalf = 0.5 * kRoomSize;
    constexpr double kMiddle = 0.5 * kRoomHeight;
    constexpr double kDoorHeight = 2.1;
    constexpr double kSide = 0.5 * (kRoomSize - kDoorWidth);
    add({0.0, kMiddle, -kHalf}, {kRoomSize, kRoomHeight}, 0.0);
    add({-kHalf, kMiddle, 0.0}, {kRoomSize, kRoomHeight}, 90.0);
    add({kHalf, kMiddle, 0.0}, {kRoomSize, kRoomHeight}, -90.0);
    // The roof has thickness: from above, where the camera starts, it could not be seen.
    SceneParts::AddBlock(world, Block{kRoom + glm::dvec3(0.0, kRoomHeight + 0.1, 0.0), {kRoomSize + 0.5, 0.2, kRoomSize + 0.5}});
    for (const double side : {-1.0, 1.0})
    {
        add({side * 0.5 * (kDoorWidth + kSide), kMiddle, kHalf}, {kSide, kRoomHeight}, 180.0);
    }
    add({0.0, 0.5 * (kDoorHeight + kRoomHeight), kHalf}, {kDoorWidth, kRoomHeight - kDoorHeight}, 180.0);
}

// A still lamp that looks from position to target.
template <typename Light>
void AddLamp(engine::World& world, const Light& light, const glm::dvec3& position, const glm::dvec3& target)
{
    world.GetRegistry().emplace<Light>(
        SceneParts::AddEntity(world, SceneParts::GetLampTransform(position, target), engine::Mobility::Static), light);
}

// One lamp of each preset, to be seen at night.
void AddLamps(engine::World& world)
{
    using engine::LightPresets;
    using engine::PointLightPreset;
    using engine::SpotLightPreset;
    // Over the plate and the chair, inside of the room and next to the fence.
    AddLamp(world, LightPresets::Make(PointLightPreset::Candle), {5.9, 0.25, 3.6}, {});
    AddLamp(world, LightPresets::Make(PointLightPreset::Bulb60W), kRoom + glm::dvec3(0.0, 2.6, 0.0), {});
    AddLamp(world, LightPresets::Make(PointLightPreset::Bulb40W), {-7.0, 2.2, -1.5}, {});
    AddLamp(world, LightPresets::Make(PointLightPreset::Bulb100W), {9.6, 2.4, -1.4}, {});
    AddLamp(world, LightPresets::Make(SpotLightPreset::StreetLamp), {0.0, 5.0, 4.0}, {0.0, 0.0, 3.5});
    AddLamp(world, LightPresets::Make(SpotLightPreset::Downlight), {-4.8, 3.4, 0.4}, {-4.8, 0.0, 0.2});
    AddLamp(world, LightPresets::Make(SpotLightPreset::Flashlight), {2.8, 1.4, 4.6}, {0.6, 2.0, -2.0});
    AddLamp(world, LightPresets::Make(SpotLightPreset::CarHeadlight), {-3.0, 0.7, 4.2}, {-11.0, 0.0, 2.0});
}

void AddShadowProps(engine::World& world)
{
    for (const Block& block : kBlocks)
    {
        SceneParts::AddBlock(world, block);
    }
    SceneParts::AddBlock(world, kSpinnerPost);
    SceneParts::AddMesh(world, "Props/Ball.rmesh", GetTransform(Prop{{}, {11.5, 2.5, -17.0}, 5.0, 0.0}));
    // Holes: a fence and trees.
    SceneParts::AddMesh(world, "Props/Fence.rmesh", GetTransform(Prop{{}, {8.2, 0.0, 0.6}, 1.0, -20.0}));
    SceneParts::AddMesh(world, "Props/Tree.rmesh", GetTransform(Prop{{}, {10.5, 0.0, -3.0}, 1.0, 0.0}));
    SceneParts::AddMesh(world, "Props/Tree.rmesh", GetTransform(Prop{{}, {-12.0, 0.0, -26.0}, 1.6, 70.0}));
    SceneParts::AddMesh(world, "Props/Tree.rmesh", GetTransform(Prop{{}, {21.0, 0.0, -34.0}, 1.8, 140.0}));
    AddRoom(world);
    for (double distance = kRowStep; distance <= kRowLength; distance += kRowStep)
    {
        for (const double side : {-kRowDistance, kRowDistance})
        {
            SceneParts::AddBlock(world, Block{{side, 1.5, -distance}, {0.25, 3.0, 0.25}});
        }
    }
}

} // namespace

core::WorldTransform SceneBuilder::GetCameraPose()
{
    core::WorldTransform pose;
    pose.m_position = {CVarCameraSide.Get(), CVarCameraHeight.Get(), CVarCameraDistance.Get()};
    pose.m_rotation = glm::angleAxis(glm::radians(static_cast<double>(CVarCameraYaw.Get())), glm::dvec3(0.0, 1.0, 0.0))
        * glm::angleAxis(glm::radians(static_cast<double>(CVarCameraPitch.Get())), glm::dvec3(1.0, 0.0, 0.0));
    return pose;
}

SceneEntities SceneBuilder::Build(engine::World& world)
{
    core::WorldTransform ground;
    ground.m_scale = {400.0, 1.0, 400.0};
    SceneParts::AddMesh(world, "Props/Ground.rmesh", ground);
    AddShadowProps(world);
    AddLamps(world);
    SceneEntities entities;
    entities.spinner =
        SceneParts::AddMesh(world, "Props/Block.rmesh", SceneParts::GetTransform(Block{{-7.5, 1.25, 1.0}, {2.6, 0.1, 0.15}}),
                            {}, engine::Mobility::Movable);
    entities.walker = SceneParts::AddMesh(world, "Props/Ball.rmesh", GetTransform(Prop{{}, {0.0, 0.4, 3.9}, 0.8, 0.0}),
                                           {}, engine::Mobility::Movable);
    for (const Prop& prop : kProps)
    {
        entities.props.push_back({SceneParts::AddMesh(world, prop.mesh, GetTransform(prop), prop.material), prop.mesh});
    }
    for (const Prop& prop : kGlass)
    {
        SceneParts::AddMesh(world, prop.mesh, GetTransform(prop));
    }

    NightSceneBuilder::Build(world); // After the props, so that the first ones that O selects are those of the front.

    entities.camera = SceneParts::AddEntity(world, GetCameraPose());
    world.GetRegistry().emplace<engine::CameraComponent>(entities.camera);
    entities.sun = SceneParts::AddEntity(world, {});
    world.GetRegistry().emplace<engine::DirectionalLightComponent>(entities.sun);
    entities.sky = world.Create();
    world.GetRegistry().emplace<engine::EnvironmentComponent>(entities.sky).m_skyTexture =
        core::AssetId::FromPath("Environment/Sky.dds");
    return entities;
}

} // namespace reality::sandbox
