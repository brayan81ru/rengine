#include "SandboxMotion.h"

#include "NightSceneBuilder.h"

#include <RealityCore/CVar/CVar.h>
#include <RealityEngine/Scene/World.h>
#include <RealityEngine/Transform/TransformComponent.h>

#include <glm/gtc/quaternion.hpp>

#include <cmath>

namespace reality::sandbox
{

namespace
{

core::CVar<float> CVarSpeed("sys.Sandbox.Motion.Speed", 1.0f, "Speed of what moves in the scene. 0 stops it.");

constexpr double kTurnSpeed = 0.6; // Radians per second.
constexpr double kWalkSpeed = 0.35; // Of the sine that gives the place.
constexpr double kWalkDistance = 9.0; // Meters, to each side.
constexpr double kSwingLength = 1.3; // Meters of the cable of the bulb.
constexpr double kSwingAngle = 0.5; // Radians, to each side.
constexpr double kSwingSpeed = 2.75; // Radians per second of the sine: sqrt(g / length), as a pendulum.

} // namespace

void SandboxMotion::Update(engine::World& world, const SceneEntities& entities, float seconds)
{
    m_time += static_cast<double>(seconds) * static_cast<double>(CVarSpeed.Get());
    const auto move = [&](engine::Entity entity, auto&& change) {
        if (!world.IsAlive(entity))
        {
            return;
        }
        core::WorldTransform transform = world.GetRegistry().get<engine::TransformComponent>(entity).GetLocal();
        change(transform);
        // None has a parent, so it cannot fail.
        static_cast<void>(world.GetTransforms().SetLocal(entity, transform));
    };
    move(entities.spinner, [&](core::WorldTransform& transform) {
        transform.m_rotation = glm::angleAxis(m_time * kTurnSpeed, glm::dvec3(0.0, 1.0, 0.0));
    });
    move(entities.walker, [&](core::WorldTransform& transform) {
        transform.m_position.x = kWalkDistance * std::sin(m_time * kWalkSpeed);
    });
    move(entities.bulb, [&](core::WorldTransform& transform) {
        const double angle = kSwingAngle * std::sin(m_time * kSwingSpeed);
        transform.m_position = NightSceneBuilder::kSwingPivot
            + glm::dvec3(std::sin(angle), -std::cos(angle), 0.0) * kSwingLength;
    });
}

} // namespace reality::sandbox
