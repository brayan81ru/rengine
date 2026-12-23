#include "SandboxLights.h"

#include <RealityCore/CVar/CVar.h>
#include <RealityEngine/Light/PointLightComponent.h>
#include <RealityEngine/Light/SpotLightComponent.h>
#include <RealityEngine/Scene/World.h>
#include <RealityEngine/Transform/TagComponent.h>

#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>

namespace reality::sandbox
{

namespace
{

core::CVar<std::int32_t> CVarCount("sys.Sandbox.Lights.Count", 256, "Point and spot lights of the scene, [0, 1024].");
core::CVar<float> CVarIntensity("sys.Sandbox.Lights.Intensity", 16.0f,
                                "Intensity of a point light of the scene, candela. A spot has eight times more.");
core::CVar<float> CVarRange("sys.Sandbox.Lights.Range", 2.0f,
                            "Range of a point light of the scene, meters. A spot reaches three times farther.");
core::CVar<bool> CVarShadows("sys.Sandbox.Lights.Shadows", false,
                             "Whether the lights of the scene that move cast shadows, more than r.Shadows.Local.MaxLights.");
core::CVar<float> CVarSpeed("sys.Sandbox.Lights.Speed", 1.0f, "Speed of the lights of the scene.");

constexpr std::int32_t kMaxCount = 1024;
constexpr double kFloorSize = 22.0; // Meters of the side of the square that they fill.
constexpr double kSpotHeight = 4.0;
constexpr float kSpotIntensity = 8.0f;
constexpr float kSpotRange = 3.0f;
constexpr float kSpotOuterAngle = 25.8f; // Degrees.
constexpr float kSpotInnerAngle = 11.5f;
constexpr engine::Tag kTag = engine::Tag::FromName("SandboxLight");

double Fraction(double value) noexcept
{
    return value - std::floor(value);
}

// A color with one component of 1 and another of 0.1, of a hue in [0, 1).
glm::vec3 GetColor(double hue) noexcept
{
    const auto channel = [hue](double offset) {
        return static_cast<float>(std::clamp(std::abs(Fraction(hue + offset) * 6.0 - 3.0) - 1.0, 0.1, 1.0));
    };
    return {channel(0.0), channel(2.0 / 3.0), channel(1.0 / 3.0)};
}

} // namespace

void SandboxLights::Update(engine::World& world, float seconds)
{
    m_time += static_cast<double>(seconds) * static_cast<double>(CVarSpeed.Get());
    engine::Registry& registry = world.GetRegistry();
    const auto count = static_cast<std::size_t>(std::clamp(CVarCount.Get(), 0, kMaxCount));
    while (m_entities.size() > count)
    {
        world.Destroy(m_entities.back());
        m_entities.pop_back();
    }
    while (m_entities.size() < count)
    {
        const bool isSpot = m_entities.size() % 4 == 3;
        const engine::Entity entity = world.Create();
        // Cannot fail: a new entity without a parent.
        static_cast<void>(world.GetTransforms().Add(entity));
        registry.emplace<engine::TagComponent>(entity).Add(kTag);
        if (isSpot)
        {
            registry.emplace<engine::SpotLightComponent>(entity);
        }
        else
        {
            registry.emplace<engine::PointLightComponent>(entity);
        }
        m_entities.push_back(entity);
    }

    const float intensity = std::max(CVarIntensity.Get(), 0.0f);
    const float range = std::max(CVarRange.Get(), 0.0f);
    const bool isCastingShadows = CVarShadows.Get();
    for (std::size_t i = 0; i < count; ++i)
    {
        // Places that fill the square evenly with any count.
        // Source: Roberts, "The Unreasonable Effectiveness of Quasirandom Sequences", 2018, the sequence R2.
        const auto index = static_cast<double>(i);
        const double x = Fraction(0.5 + index * 0.7548776662466927);
        const double z = Fraction(0.5 + index * 0.5698402909980532);
        const double random = Fraction(index * std::numbers::phi);
        // Most of them near the floor.
        const double height = 0.3 + 4.5 * std::pow(Fraction(index * std::numbers::sqrt2), 2.0);
        const double angle = 2.0 * std::numbers::pi * random + m_time * (0.4 + 0.6 * random) * (i % 2 == 0 ? 1.0 : -1.0);
        const double radius = 0.4 + 0.8 * random;

        const engine::Entity entity = m_entities[i];
        core::WorldTransform transform;
        transform.m_position = {(x - 0.5) * kFloorSize + std::cos(angle) * radius, height,
                                (z - 0.5) * kFloorSize + std::sin(angle) * radius};
        if (auto* const spot = registry.try_get<engine::SpotLightComponent>(entity))
        {
            transform.m_position.y = kSpotHeight;
            transform.m_rotation = glm::angleAxis(glm::radians(-90.0), glm::dvec3(1.0, 0.0, 0.0)); // Downwards.
            *spot = {.m_color = GetColor(random),
                     .m_intensity = intensity * kSpotIntensity,
                     .m_unit = engine::LightUnit::Candela,
                     .m_range = range * kSpotRange,
                     .m_innerAngle = kSpotInnerAngle,
                     .m_outerAngle = kSpotOuterAngle,
                     .m_castShadows = isCastingShadows};
        }
        else
        {
            registry.get<engine::PointLightComponent>(entity) = {.m_color = GetColor(random),
                                                                 .m_intensity = intensity,
                                                                 .m_unit = engine::LightUnit::Candela,
                                                                 .m_range = range,
                                                                 .m_castShadows = isCastingShadows};
        }
        // It only fails under a parent, which these do not have.
        static_cast<void>(world.GetTransforms().SetLocal(entity, transform));
    }
}

void SandboxLights::Reset(engine::World& world)
{
    std::vector<engine::Entity> loaded;
    for (const auto [entity, tags] : world.GetRegistry().view<engine::TagComponent>().each())
    {
        if (tags.Has(kTag))
        {
            loaded.push_back(entity);
        }
    }
    for (const engine::Entity entity : loaded)
    {
        world.Destroy(entity);
    }
    m_entities.clear();
}

} // namespace reality::sandbox
