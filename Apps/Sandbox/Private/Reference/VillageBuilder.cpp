#include "VillageBuilder.h"

#include "../SceneParts.h"
#include "VillageRoute.h"

#include <RealityCore/Formats/AssetId.h>
#include <RealityEngine/Camera/CameraComponent.h>
#include <RealityEngine/Environment/EnvironmentComponent.h>
#include <RealityEngine/Light/DirectionalLightComponent.h>
#include <RealityEngine/Light/PointLightComponent.h>
#include <RealityEngine/RenderBridge/MeshComponent.h>
#include <RealityEngine/Scene/World.h>

#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <cmath>
#include <random>
#include <string_view>
#include <utility>
#include <vector>

namespace reality::sandbox
{

namespace
{

using Block = SceneParts::Block;

// Meters. The main street goes along -Z and the other one along X.
constexpr double kStreetHalfWidth = 4.0;
constexpr double kStreetStart = 24.0;
constexpr double kStreetEnd = -136.0;
constexpr double kCrossing = -60.0; // Z of the middle of the other street.
constexpr double kCrossHalfLength = 72.0;
constexpr double kPatch = 4.0; // Side of the mesh of the street.
constexpr double kHouseStep = 11.0;
constexpr double kHouseAway = kStreetHalfWidth + 4.0; // From the middle of the street to the one of a house.
constexpr double kBackRow = 26.0; // X of the houses behind those of the main street.
constexpr double kForestRadius = 190.0;

constexpr int kTrees = 620;
constexpr int kBushes = 520;
constexpr int kRocks = 240;
constexpr int kFarGrass = 1500;
constexpr int kVillagers = 24;
constexpr int kLanternBearers = 6; // The first ones of them.

class Village
{
public:
    explicit Village(engine::World& world)
        : m_world(world)
    {
    }

    VillageEntities Build()
    {
        AddGround();
        AddHouses();
        AddLamps();
        AddMarket();
        AddWindmill();
        AddPlants();
        AddVillagers();

        SceneEntities& scene = m_result.scene;
        scene.camera = SceneParts::AddEntity(m_world, VillageRoute::GetPose(0.0));
        m_world.GetRegistry().emplace<engine::CameraComponent>(scene.camera);
        scene.sun = SceneParts::AddEntity(m_world, {});
        m_world.GetRegistry().emplace<engine::DirectionalLightComponent>(scene.sun);
        scene.sky = m_world.Create();
        m_world.GetRegistry().emplace<engine::EnvironmentComponent>(scene.sky).m_skyTexture =
            core::AssetId::FromPath("Environment/Sky.dds");
        return std::move(m_result);
    }

private:
    // In [low, high). The distributions of the standard library are not the same in all of them, but the generator is.
    double Random(double low, double high)
    {
        return low + (high - low) * (static_cast<double>(m_generator()) / 4294967296.0);
    }

    engine::Entity Add(std::string_view mesh, const glm::dvec3& position, double scale = 1.0, double yaw = 0.0,
                       engine::Mobility mobility = engine::Mobility::Static)
    {
        return SceneParts::AddMesh(m_world, mesh, SceneParts::GetTransform(Block{position, glm::dvec3(scale), yaw}), {},
                                   mobility);
    }

    engine::Entity AddLight(const glm::dvec3& position, float lumens, float range, float sourceRadius,
                            engine::Mobility mobility = engine::Mobility::Static)
    {
        core::WorldTransform transform;
        transform.m_position = position;
        const engine::Entity entity = SceneParts::AddEntity(m_world, transform, mobility);
        engine::PointLightComponent& light = m_world.GetRegistry().emplace<engine::PointLightComponent>(entity);
        light.m_color = {1.0f, 0.62f, 0.3f};
        light.m_intensity = lumens;
        light.m_range = range;
        light.m_sourceRadius = sourceRadius;
        return entity;
    }

    void AddGround()
    {
        core::WorldTransform meadow;
        meadow.m_scale = {500.0, 1.0, 500.0};
        meadow.m_position = {0.0, 0.0, kCrossing};
        SceneParts::AddMesh(m_world, "Village/Meadow.rmesh", meadow);
        for (double z = kStreetStart - 0.5 * kPatch; z > kStreetEnd; z -= kPatch)
        {
            for (const double x : {-0.5 * kPatch, 0.5 * kPatch})
            {
                Add("Village/Street.rmesh", {x, 0.0, z});
            }
        }
        for (double x = kStreetHalfWidth + 0.5 * kPatch; x < kCrossHalfLength; x += kPatch)
        {
            for (const double side : {-1.0, 1.0})
            {
                Add("Village/Street.rmesh", {side * x, 0.0, kCrossing - 0.5 * kPatch});
                Add("Village/Street.rmesh", {side * x, 0.0, kCrossing + 0.5 * kPatch});
            }
        }
    }

    // yaw: the front looks at +Z with 0. hasLantern: at the door.
    void AddHouse(const glm::dvec3& position, double yaw, bool hasLantern)
    {
        Add("Village/House.rmesh", position, 1.0, yaw);
        Add("Village/HouseGlass.rmesh", position, 1.0, yaw);
        m_houses.push_back(position);
        const glm::dquat rotation = SceneParts::GetTransform(Block{position, glm::dvec3(1.0), yaw}).m_rotation;
        if (hasLantern)
        {
            AddLight(position + rotation * glm::dvec3(0.95, 2.35, 3.45), 1500.0f, 5.0f, 0.03f);
        }
        for (const double x : {-3.3, -2.6, 2.9})
        {
            const glm::dvec3 place(x + Random(-0.1, 0.1), 0.0, 3.55 + Random(0.0, 0.15));
            Add("Village/Barrel.rmesh", position + rotation * place, Random(0.85, 1.0), Random(0.0, 360.0));
        }
        const double crate = Random(0.45, 0.65);
        Add("Props/Crate.rmesh", position + rotation * glm::dvec3(1.95, 0.5 * crate, 3.6), crate, yaw + Random(-15.0, 15.0));
    }

    void AddHouses()
    {
        for (double z = kStreetStart - 6.0; z > kStreetEnd + 5.0; z -= kHouseStep)
        {
            if (std::abs(z - kCrossing) < kHouseAway + 3.0)
            {
                continue;
            }
            AddHouse({-kHouseAway, 0.0, z}, 90.0, true);
            AddHouse({kHouseAway, 0.0, z}, -90.0, true);
        }
        for (double x = 17.0; x < kCrossHalfLength; x += kHouseStep)
        {
            for (const double side : {-1.0, 1.0})
            {
                AddHouse({side * x, 0.0, kCrossing - kHouseAway}, 0.0, true);
                AddHouse({side * x, 0.0, kCrossing + kHouseAway}, 180.0, true);
            }
        }
        for (double z = 16.0; z > -96.0; z -= 14.0)
        {
            if (std::abs(z - kCrossing) < 18.0)
            {
                continue;
            }
            for (const double side : {-1.0, 1.0})
            {
                AddHouse({side * (kBackRow + Random(-1.5, 1.5)), 0.0, z}, Random(-25.0, 25.0), false);
                for (int i = 0; i < 4; ++i)
                {
                    Add("Props/Fence.rmesh", {side * (kBackRow - 5.0 + 2.0 * i), 0.0, z + 7.0});
                }
            }
        }
    }

    void AddLamp(const glm::dvec3& position)
    {
        Add("Village/Lamp.rmesh", position);
        AddLight(position + glm::dvec3(0.0, 3.88, 0.0), 9000.0f, 11.0f, 0.06f);
    }

    void AddLamps()
    {
        for (double z = kStreetStart - 0.5; z > kStreetEnd; z -= kHouseStep)
        {
            if (std::abs(z - kCrossing) > kStreetHalfWidth)
            {
                AddLamp({-kStreetHalfWidth + 0.3, 0.0, z});
                AddLamp({kStreetHalfWidth - 0.3, 0.0, z});
            }
        }
        for (double x = 11.5; x < kCrossHalfLength; x += kHouseStep)
        {
            for (const double side : {-1.0, 1.0})
            {
                AddLamp({side * x, 0.0, kCrossing - kStreetHalfWidth + 0.3});
                AddLamp({side * x, 0.0, kCrossing + kStreetHalfWidth - 0.3});
            }
        }
    }

    // Tables with bottles of glass where the streets cross.
    void AddMarket()
    {
        for (int i = 0; i < 6; ++i)
        {
            const glm::dvec3 table(i % 2 == 0 ? -2.6 : 2.6, 0.0, kCrossing + 9.0 + 4.0 * (i / 2));
            SceneParts::AddBlock(m_world, {table + glm::dvec3(0.0, 0.8, 0.0), {0.9, 0.06, 2.4}});
            for (const double x : {-0.38, 0.38})
            {
                for (const double z : {-1.1, 1.1})
                {
                    SceneParts::AddBlock(m_world, {table + glm::dvec3(x, 0.385, z), {0.07, 0.77, 0.07}});
                }
            }
            for (int bottle = 0; bottle < 8; ++bottle)
            {
                const double size = Random(0.12, 0.24);
                Add("Props/GlassBall.rmesh",
                    table + glm::dvec3(Random(-0.3, 0.3), 0.83 + 0.5 * size, -1.0 + 0.28 * bottle), size);
            }
        }
    }

    void AddWindmill()
    {
        const glm::dvec3 tower(-22.0, 0.0, -112.0);
        SceneParts::AddBlock(m_world, {tower + glm::dvec3(0.0, 7.0, 0.0), {5.0, 14.0, 5.0}});
        SceneParts::AddBlock(m_world, {tower + glm::dvec3(0.0, 14.4, 0.0), {5.8, 0.8, 5.8}});
        const glm::dvec3 axis = tower + glm::dvec3(0.0, 11.5, 3.0);
        m_result.movers.push_back({.entity = Add("Village/Sails.rmesh", axis, 1.0, 0.0, engine::Mobility::Movable),
                                   .start = axis,
                                   .end = axis,
                                   .speed = 0.7});
    }

    // Whether something of that size fits: out of the streets, of the houses and of the way of the camera.
    bool IsFree(const glm::dvec3& position, double radius) const
    {
        const bool isInMain = std::abs(position.x) < kStreetHalfWidth + radius && position.z > kStreetEnd - radius
            && position.z < kStreetStart + radius;
        const bool isInCross =
            std::abs(position.z - kCrossing) < kStreetHalfWidth + radius && std::abs(position.x) < kCrossHalfLength + radius;
        const auto isNear = [&](const glm::dvec3& other, double distance) {
            return std::hypot(position.x - other.x, position.z - other.z) < distance + radius;
        };
        if (isInMain || isInCross
            || std::ranges::any_of(m_houses, [&](const glm::dvec3& house) { return isNear(house, 4.6); }))
        {
            return false;
        }
        for (int i = 0; i <= 90; ++i)
        {
            const glm::dvec3 camera = VillageRoute::GetPose(i / 90.0).m_position;
            if (camera.y < 12.0 && radius > 1.0 && isNear(camera, 2.5))
            {
                return false;
            }
        }
        return true;
    }

    // Anywhere of the forest.
    glm::dvec3 GetForestPlace()
    {
        while (true)
        {
            const glm::dvec3 place(Random(-kForestRadius, kForestRadius), 0.0, Random(-kForestRadius, kForestRadius));
            if (glm::length(place) < kForestRadius)
            {
                return place + glm::dvec3(0.0, 0.0, kCrossing);
            }
        }
    }

    void AddGrass(const glm::dvec3& position)
    {
        if (!IsFree(position, 0.6))
        {
            return;
        }
        const engine::Entity grass =
            Add("Village/Grass.rmesh", position, Random(0.9, 1.25), 90.0 * std::floor(Random(0.0, 4.0)));
        m_world.GetRegistry().get<engine::MeshComponent>(grass).m_castShadows = false;
    }

    template <typename Function>
    void Scatter(int count, double radius, Function&& add)
    {
        for (int i = 0; i < count;)
        {
            const glm::dvec3 place = GetForestPlace();
            if (IsFree(place, radius))
            {
                add(place);
                ++i;
            }
        }
    }

    void AddPlants()
    {
        // Between the rows of houses.
        for (double z = 20.0; z > -130.0; z -= 9.0)
        {
            for (const double x : {-16.5, 16.5})
            {
                const glm::dvec3 place(x + Random(-1.0, 1.0), 0.0, z);
                if (IsFree(place, 1.2))
                {
                    Add("Village/Oak.rmesh", place, Random(0.7, 0.95), Random(0.0, 360.0));
                }
            }
        }
        Scatter(kTrees, 3.0, [this](const glm::dvec3& place) {
            // Bigger and denser out of the village, which stays open.
            if (std::abs(place.x) > 42.0 || place.z < -112.0 || place.z > 30.0)
            {
                Add("Village/Oak.rmesh", place, Random(0.9, 1.7), Random(0.0, 360.0));
            }
        });
        Scatter(kBushes, 0.8, [this](const glm::dvec3& place) {
            Add("Village/Bush.rmesh", place, Random(0.7, 1.8), Random(0.0, 360.0));
        });
        Scatter(kRocks, 1.5, [this](const glm::dvec3& place) {
            Add("Village/Rock.rmesh", place + glm::dvec3(0.0, 0.1, 0.0), Random(0.25, 1.5), Random(0.0, 360.0));
        });
        for (double z = 30.0; z > -140.0; z -= 2.0)
        {
            for (double x = 12.0; x < 48.0; x += 2.0)
            {
                AddGrass({x + Random(-0.3, 0.3), 0.0, z + Random(-0.3, 0.3)});
                AddGrass({-x + Random(-0.3, 0.3), 0.0, z + Random(-0.3, 0.3)});
            }
        }
        for (int i = 0; i < kFarGrass; ++i)
        {
            AddGrass(GetForestPlace());
        }
    }

    void AddVillagers()
    {
        for (int i = 0; i < kVillagers; ++i)
        {
            VillageMover walker;
            const double lane = Random(-3.0, 3.0);
            if (i % 3 != 2)
            {
                walker.start = {lane, 0.03, kStreetStart - 2.0};
                walker.end = {lane, 0.03, kStreetEnd + 4.0};
            }
            else
            {
                walker.start = {-kCrossHalfLength + 4.0, 0.03, kCrossing + lane};
                walker.end = {kCrossHalfLength - 4.0, 0.03, kCrossing + lane};
            }
            walker.speed = Random(0.9, 1.6);
            // All along the way, in both directions.
            walker.phase = 2.0 * glm::length(walker.end - walker.start) * (i * 0.381966 - std::floor(i * 0.381966));
            walker.entity =
                Add("Village/Villager.rmesh", walker.start, 1.0, 0.0, engine::Mobility::Movable);
            m_result.movers.push_back(walker);
            if (i < kLanternBearers)
            {
                walker.entity = AddLight(walker.start, 1500.0f, 7.0f, 0.03f, engine::Mobility::Movable);
                walker.offset = {0.42, 1.0, 0.45};
                m_result.movers.push_back(walker);
            }
        }
    }

    engine::World& m_world;
    VillageEntities m_result;
    std::vector<glm::dvec3> m_houses;
    std::mt19937 m_generator{95};
};

} // namespace

VillageEntities VillageBuilder::Build(engine::World& world)
{
    return Village(world).Build();
}

} // namespace reality::sandbox
