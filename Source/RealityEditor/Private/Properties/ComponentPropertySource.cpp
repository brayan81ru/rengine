#include <RealityEditor/Properties/ComponentPropertySource.h>

#include "PropertyValues.h"

#include <RealityEditor/Properties/PropertyAddress.h>
#include <RealityEditor/Scene/IEditedScene.h>
#include <RealityEngine/Scene/World.h>
#include <RealityEngine/Serialization/ComponentRegistry.h>
#include <RealityEngine/Serialization/SceneContext.h>
#include <RealityEngine/Serialization/SceneEntityIds.h>

#include <utility>

namespace reality::editor
{

const core::TypeRegistry& ComponentPropertySource::GetTypes() const noexcept
{
    return m_scene.GetContext().types;
}

PropertyDescription ComponentPropertySource::Describe(const PropertyAddress& address) const
{
    const engine::ComponentType* const component = m_scene.GetContext().components.Find(address.m_component);
    return component != nullptr ? PropertyValues::Describe(*component->m_type, address.m_path) : PropertyDescription{};
}

PropertyValue ComponentPropertySource::Read(PropertyObject object, const PropertyAddress& address) const
{
    const engine::SceneContext context = m_scene.GetContext();
    const engine::ComponentType* const component = context.components.Find(address.m_component);
    const engine::Entity entity = context.ids.Find(object.GetEntity());
    if (component == nullptr || entity == engine::kNullEntity)
    {
        return {};
    }
    // Only read: PropertyTarget has no const version.
    void* const live = const_cast<void*>(component->m_getConst(context.world.GetRegistry(), entity));
    if (live == nullptr)
    {
        return {};
    }
    const core::PropertyTarget source = PropertyValues::Find(*component->m_type, live, address.m_path);
    if (source.m_type == nullptr)
    {
        return {};
    }
    PropertyValue value = PropertyValues::MakeComponent(*component);
    const core::PropertyTarget copy = PropertyValues::Find(*component->m_type, value.m_value, address.m_path);
    if (!PropertyValues::Copy(context.types, *source.m_type, source.m_value, copy.m_value))
    {
        return {};
    }
    value.m_type = copy.m_type;
    value.m_value = copy.m_value;
    return value;
}

PropertyValue ComponentPropertySource::ReadDefault(const PropertyAddress& address) const
{
    const engine::ComponentType* const component = m_scene.GetContext().components.Find(address.m_component);
    if (component == nullptr)
    {
        return {};
    }
    PropertyValue value = PropertyValues::MakeComponent(*component);
    const core::PropertyTarget target = PropertyValues::Find(*component->m_type, value.m_value, address.m_path);
    if (target.m_type == nullptr)
    {
        return {};
    }
    value.m_type = target.m_type;
    value.m_value = target.m_value;
    return value;
}

PropertyWriteResult ComponentPropertySource::Write(PropertyObject object, const PropertyAddress& address,
                                                   const PropertyValue& value, std::uint8_t components)
{
    const engine::SceneContext context = m_scene.GetContext();
    const engine::ComponentType* const component = context.components.Find(address.m_component);
    const engine::Entity entity = context.ids.Find(object.GetEntity());
    if (component == nullptr || entity == engine::kNullEntity)
    {
        return PropertyWriteResult::NotFound;
    }
    engine::Registry& registry = context.world.GetRegistry();
    void* const live = component->m_get(registry, entity);
    const core::PropertyTarget target =
        live != nullptr ? PropertyValues::Find(*component->m_type, live, address.m_path) : core::PropertyTarget{};
    if (target.m_type == nullptr)
    {
        return PropertyWriteResult::NotFound;
    }
    const PropertyWriteResult result = PropertyValues::Assign(context.types, target, value, components);
    if (result == PropertyWriteResult::Success)
    {
        component->m_notifyChange(registry, entity);
    }
    return result;
}

bool ComponentPropertySource::IsReadOnly(PropertyObject, const PropertyAddress&) const
{
    return false;
}

} // namespace reality::editor
