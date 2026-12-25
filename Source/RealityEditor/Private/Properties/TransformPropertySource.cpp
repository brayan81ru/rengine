#include <RealityEditor/Properties/TransformPropertySource.h>

#include "PropertyValues.h"

#include <RealityCore/Math/WorldTransform.h>
#include <RealityCore/Reflection/TypeRegistry.h>
#include <RealityEditor/Properties/PropertyAddress.h>
#include <RealityEditor/Scene/IEditedScene.h>
#include <RealityEngine/Scene/World.h>
#include <RealityEngine/Serialization/SceneContext.h>
#include <RealityEngine/Serialization/SceneEntityIds.h>
#include <RealityEngine/Transform/TransformComponent.h>

#include <glm/gtc/quaternion.hpp>

#include <cmath>
#include <memory>

namespace reality::editor
{
namespace
{

// Squared lengths this close to 1 are left as they are, bit by bit.
constexpr double kNormalizedTolerance = 1e-12;
constexpr double kMinRotationLength = 1e-12; // Squared.

const core::TypeInfo* FindType(IEditedScene& scene)
{
    return scene.GetContext().types.Find<engine::TransformComponent>();
}

bool IsFinite(const glm::dvec3& value) noexcept
{
    return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
}

// The value at path inside of a copy of component.
PropertyValue MakeValue(IEditedScene& scene, const engine::TransformComponent& component, std::string_view path)
{
    const core::TypeInfo* const type = FindType(scene);
    auto owner = std::make_shared<engine::TransformComponent>(component);
    const core::PropertyTarget target =
        type != nullptr ? PropertyValues::Find(*type, owner.get(), path) : core::PropertyTarget{};
    return target.m_type != nullptr ? PropertyValue{target.m_type, std::move(owner), target.m_value} : PropertyValue{};
}

} // namespace

const core::TypeRegistry& TransformPropertySource::GetTypes() const noexcept
{
    return m_scene.GetContext().types;
}

PropertyDescription TransformPropertySource::Describe(const PropertyAddress& address) const
{
    const core::TypeInfo* const type = FindType(m_scene);
    return type != nullptr && address.m_component == kComponent ? PropertyValues::Describe(*type, address.m_path)
                                                                : PropertyDescription{};
}

PropertyValue TransformPropertySource::Read(PropertyObject object, const PropertyAddress& address) const
{
    const engine::SceneContext context = m_scene.GetContext();
    const engine::Entity entity = context.ids.Find(object.GetEntity());
    const engine::TransformComponent* const component = entity != engine::kNullEntity
        ? context.world.GetRegistry().try_get<engine::TransformComponent>(entity)
        : nullptr;
    if (component == nullptr || address.m_component != kComponent)
    {
        return {};
    }
    return MakeValue(m_scene, *component, address.m_path);
}

PropertyValue TransformPropertySource::ReadDefault(const PropertyAddress& address) const
{
    return address.m_component == kComponent ? MakeValue(m_scene, engine::TransformComponent{}, address.m_path)
                                             : PropertyValue{};
}

PropertyWriteResult TransformPropertySource::Write(PropertyObject object, const PropertyAddress& address,
                                                   const PropertyValue& value, std::uint8_t components)
{
    const engine::SceneContext context = m_scene.GetContext();
    const engine::Entity entity = context.ids.Find(object.GetEntity());
    engine::Registry& registry = context.world.GetRegistry();
    const engine::TransformComponent* const component =
        entity != engine::kNullEntity ? registry.try_get<engine::TransformComponent>(entity) : nullptr;
    if (component == nullptr || address.m_component != kComponent)
    {
        return PropertyWriteResult::NotFound;
    }
    if (address.m_path.empty())
    {
        return PropertyWriteResult::ReadOnly; // Only its properties are written.
    }
    // A copy with the new value, which TransformHierarchy then takes.
    engine::TransformComponent changed = *component;
    const core::TypeInfo* const type = FindType(m_scene);
    const core::PropertyTarget target =
        type != nullptr ? PropertyValues::Find(*type, &changed, address.m_path) : core::PropertyTarget{};
    if (target.m_type == nullptr)
    {
        return PropertyWriteResult::NotFound;
    }
    const std::uint8_t* const layer = value.Get<std::uint8_t>();
    if (address.m_path == "Layer" && (layer == nullptr || *layer >= engine::LayerMask::kLayerCount))
    {
        return PropertyWriteResult::Rejected;
    }
    if (const PropertyWriteResult result = PropertyValues::Assign(context.types, target, value, components);
        result != PropertyWriteResult::Success)
    {
        return result;
    }

    engine::TransformHierarchy& transforms = context.world.GetTransforms();
    if (address.m_path == "Layer")
    {
        registry.patch<engine::TransformComponent>(
            entity, [layer](engine::TransformComponent& live) { live.SetLayer(*layer); });
        return PropertyWriteResult::Success;
    }
    if (address.m_path == "Mobility")
    {
        const engine::Mobility mobility = changed.GetMobility();
        return mobility <= engine::Mobility::Movable
                && transforms.SetMobility(entity, mobility) == engine::TransformResult::Success
            ? PropertyWriteResult::Success
            : PropertyWriteResult::Rejected;
    }
    core::WorldTransform local = changed.GetLocal();
    const double length = glm::dot(local.m_rotation, local.m_rotation);
    if (!IsFinite(local.m_position) || !IsFinite(local.m_scale) || !std::isfinite(length)
        || length < kMinRotationLength)
    {
        return PropertyWriteResult::Rejected;
    }
    if (std::abs(length - 1.0) > kNormalizedTolerance)
    {
        local.m_rotation = glm::normalize(local.m_rotation);
    }
    return transforms.SetLocal(entity, local) == engine::TransformResult::Success ? PropertyWriteResult::Success
                                                                                  : PropertyWriteResult::Rejected;
}

bool TransformPropertySource::IsReadOnly(PropertyObject, const PropertyAddress& address) const
{
    return address.m_path.empty();
}

} // namespace reality::editor
