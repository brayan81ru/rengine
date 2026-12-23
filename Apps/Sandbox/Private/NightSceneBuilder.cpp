#include "NightSceneBuilder.h"

#include "SceneParts.h"

#include <RealityEngine/Light/LightPresets.h>
#include <RealityEngine/Scene/World.h>
#include <RealityEngine/Transform/TagComponent.h>

namespace reality::sandbox
{

namespace
{

using Block = SceneParts::Block;

void AddBulb(engine::World& world, engine::PointLightPreset preset, const glm::dvec3& position, float range)
{
    core::WorldTransform transform;
    transform.m_position = position;
    engine::PointLightComponent light = engine::LightPresets::Make(preset);
    light.m_range = range;
    world.GetRegistry().emplace<engine::PointLightComponent>(
        SceneParts::AddEntity(world, transform, engine::Mobility::Static), light);
}

void AddCageRoom(engine::World& world)
{
    constexpr glm::dvec3 kCenter(12.0, 0.0, 15.0);
    constexpr double kSize = 5.0; // Inside.
    constexpr double kHeight = 3.0;
    constexpr double kWall = 0.1;
    constexpr double kOuter = kSize + 2.0 * kWall;
    constexpr double kAway = 0.5 * (kSize + kWall);
    const Block walls[] = {
        {{-kAway, 0.5 * kHeight, 0.0}, {kWall, kHeight, kOuter}},
        {{kAway, 0.5 * kHeight, 0.0}, {kWall, kHeight, kOuter}},
        {{0.0, 0.5 * kHeight, kAway}, {kOuter, kHeight, kWall}},
        {{0.0, kHeight + 0.5 * kWall, 0.0}, {kOuter, kWall, kOuter}},
        // At the sides of the door, which looks at the initial camera.
        {{-1.75, 0.5 * kHeight, -kAway}, {1.7, kHeight, kWall}},
        {{1.75, 0.5 * kHeight, -kAway}, {1.7, kHeight, kWall}},
        {{0.0, kHeight - 0.35, -kAway}, {1.8, 0.7, kWall}},
    };
    for (Block wall : walls)
    {
        wall.position += kCenter;
        SceneParts::AddBlock(world, wall);
    }

    // A cage around the bulb, with bars in the edges and in the corners of the cube.
    const glm::dvec3 bulb = kCenter + glm::dvec3(0.0, 1.5, 0.0);
    constexpr double kHalf = 0.45;
    constexpr double kBar = 0.015;
    for (int i = -2; i <= 2; ++i)
    {
        const double place = 0.5 * kHalf * i;
        for (const double side : {-kHalf, kHalf})
        {
            SceneParts::AddBlock(world, {bulb + glm::dvec3(place, 0.0, side), {kBar, 2.0 * kHalf, kBar}});
            SceneParts::AddBlock(world, {bulb + glm::dvec3(place, side, 0.0), {kBar, kBar, 2.0 * kHalf}});
            if (i != -2 && i != 2)
            {
                SceneParts::AddBlock(world, {bulb + glm::dvec3(side, 0.0, place), {kBar, 2.0 * kHalf, kBar}});
            }
            SceneParts::AddBlock(world, {bulb + glm::dvec3(0.0, side, place), {2.0 * kHalf, kBar, kBar}});
        }
    }
    AddBulb(world, engine::PointLightPreset::Bulb100W, bulb, 8.0f);
}

void AddTable(engine::World& world)
{
    constexpr glm::dvec3 kCenter(5.5, 0.0, 14.0);
    constexpr double kTop = 0.75;
    SceneParts::AddBlock(world, {kCenter + glm::dvec3(0.0, kTop - 0.02, 0.0), {1.4, 0.04, 0.8}});
    for (const double x : {-0.64, 0.64})
    {
        for (const double z : {-0.34, 0.34})
        {
            SceneParts::AddBlock(world, {kCenter + glm::dvec3(x, 0.5 * (kTop - 0.04), z), {0.05, kTop - 0.04, 0.05}});
        }
    }
    // The lamp: a foot and a shade of four sides, open above and below.
    const glm::dvec3 lamp = kCenter + glm::dvec3(-0.3, kTop, 0.05);
    SceneParts::AddBlock(world, {lamp + glm::dvec3(0.0, 0.01, 0.0), {0.16, 0.02, 0.16}});
    SceneParts::AddBlock(world, {lamp + glm::dvec3(0.0, 0.18, 0.0), {0.02, 0.32, 0.02}});
    for (const double side : {-0.12, 0.12})
    {
        SceneParts::AddBlock(world, {lamp + glm::dvec3(side, 0.42, 0.0), {0.006, 0.2, 0.246}});
        SceneParts::AddBlock(world, {lamp + glm::dvec3(0.0, 0.42, side), {0.246, 0.2, 0.006}});
    }
    AddBulb(world, engine::PointLightPreset::Bulb40W, lamp + glm::dvec3(0.0, 0.42, 0.0), 6.0f);
    // On the table: a crate, a ball and a sheet of 3 mm.
    SceneParts::AddMesh(world, "Props/Crate.rmesh",
                        SceneParts::GetTransform({kCenter + glm::dvec3(0.25, kTop + 0.08, 0.12), glm::dvec3(0.16), 25.0}));
    SceneParts::AddMesh(world, "Props/Ball.rmesh",
                        SceneParts::GetTransform({kCenter + glm::dvec3(0.05, kTop + 0.05, -0.2), glm::dvec3(0.1)}));
    SceneParts::AddBlock(world, {kCenter + glm::dvec3(0.42, kTop + 0.0015, -0.18), {0.2, 0.003, 0.14}, 12.0});
}

void AddSwingingBulb(engine::World& world)
{
    const glm::dvec3 floor(NightSceneBuilder::kSwingPivot.x, 0.0, NightSceneBuilder::kSwingPivot.z);
    SceneParts::AddMesh(world, "Props/Crate.rmesh",
                        SceneParts::GetTransform({floor + glm::dvec3(-0.9, 0.35, 0.5), glm::dvec3(0.7), 20.0}));
    SceneParts::AddMesh(world, "Props/Crate.rmesh",
                        SceneParts::GetTransform({floor + glm::dvec3(0.8, 0.25, 0.1), glm::dvec3(0.5), -35.0}));
    SceneParts::AddMesh(world, "Props/Knot.rmesh",
                        SceneParts::GetTransform({floor + glm::dvec3(0.1, 0.45, 1.3), glm::dvec3(1.0), 40.0}));
    core::WorldTransform transform;
    transform.m_position = NightSceneBuilder::kSwingPivot;
    const engine::Entity bulb = SceneParts::AddEntity(world, transform);
    engine::PointLightComponent light = engine::LightPresets::Make(engine::PointLightPreset::Bulb60W);
    light.m_range = 7.0f;
    world.GetRegistry().emplace<engine::PointLightComponent>(bulb, light);
    world.GetRegistry().emplace<engine::TagComponent>(bulb).Add(NightSceneBuilder::kSwingingBulb);
}

void AddPosts(engine::World& world)
{
    constexpr double kStep = 5.0;
    constexpr float kRadii[] = {0.01f, 0.05f, 0.2f};
    double x = -5.0;
    for (const float radius : kRadii)
    {
        SceneParts::AddBlock(world, {{x, 1.0, 14.5}, {0.1, 2.0, 0.1}});
        engine::SpotLightComponent light;
        light.m_color = glm::vec3(1.0f, 0.85f, 0.7f);
        light.m_range = 9.0f;
        light.m_innerAngle = 18.0f;
        light.m_outerAngle = 26.0f;
        light.m_sourceRadius = radius;
        world.GetRegistry().emplace<engine::SpotLightComponent>(
            SceneParts::AddEntity(world, SceneParts::GetLampTransform({x, 2.2, 12.0}, {x, 0.9, 15.5}),
                                  engine::Mobility::Static),
            light);
        x -= kStep;
    }
    SceneParts::AddBlock(world, {{-10.0, 1.5, 17.5}, {15.0, 3.0, 0.2}}); // Where the shadows end.
}

void AddCorridor(engine::World& world)
{
    constexpr int kPairs = 24;
    constexpr double kStart = 22.0;
    constexpr double kStep = 4.0;
    constexpr double kHalfWidth = 2.5;
    constexpr double kLength = kPairs * kStep;
    for (const double side : {-1.0, 1.0})
    {
        SceneParts::AddBlock(world, {{side * (kHalfWidth + 0.1), 1.5, kStart + 0.5 * kLength}, {0.2, 3.0, kLength}});
    }
    for (int i = 0; i < kPairs; ++i)
    {
        const double z = kStart + kStep * (i + 0.5);
        for (const double side : {-1.0, 1.0})
        {
            AddBulb(world, engine::PointLightPreset::Bulb40W, {side * (kHalfWidth - 0.35), 2.3, z}, 4.0f);
            SceneParts::AddBlock(world, {{side * (kHalfWidth - 0.15), 1.5, z + 0.5 * kStep}, {0.3, 3.0, 0.3}});
        }
        // Something different in the way, at one side and at the other.
        const double x = i % 2 == 0 ? 1.1 : -1.1;
        SceneParts::AddMesh(world, i % 3 == 0 ? "Props/Ball.rmesh" : "Props/Crate.rmesh",
                            SceneParts::GetTransform({{x, 0.3, z + 0.7}, glm::dvec3(0.6), 17.0 * i}));
    }
}

} // namespace

void NightSceneBuilder::Build(engine::World& world)
{
    AddCageRoom(world);
    AddTable(world);
    AddSwingingBulb(world);
    AddPosts(world);
    AddCorridor(world);
}

} // namespace reality::sandbox
