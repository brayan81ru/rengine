#include <RealityEngine/Serialization/SceneLoader.h>

#include <RealityCore/Reflection/PropertyPath.h>
#include <RealityCore/Reflection/TypeRegistry.h>
#include <RealityEngine/Scene/World.h>
#include <RealityEngine/Serialization/PrefabInstanceComponent.h>
#include <RealityEngine/Serialization/PrefabMemberComponent.h>
#include <RealityEngine/Serialization/SceneData.h>
#include <RealityEngine/Serialization/SceneEntityIds.h>
#include <RealityEngine/Transform/RootOrderComponent.h>

#include "Serialization/SceneCreation.h"
#include "Serialization/SceneDataValidator.h"
#include "Serialization/SceneExpander.h"

#include <algorithm>
#include <cstdint>
#include <utility>

namespace reality::engine
{

namespace
{

// Gives the roots of a file their place, after those that the World has. The members of an instance are not roots of
// the file, although some have no parent.
void AssignOrder(World& world, const std::vector<Entity>& roots)
{
    Registry& registry = world.GetRegistry();
    std::uint64_t next = 0;
    for (const auto [entity, order] : registry.view<RootOrderComponent>().each())
    {
        next = std::max(next, order.m_order + 1);
    }
    for (const Entity root : roots)
    {
        const PrefabMemberComponent* const member = registry.try_get<PrefabMemberComponent>(root);
        if (member == nullptr || member->m_instance == root)
        {
            registry.emplace<RootOrderComponent>(root, next++);
        }
    }
}

} // namespace

SceneError SceneLoader::Load(const SceneData& data, std::vector<Entity>* roots)
{
    if (SceneError error = SceneDataValidator::Check(data, core::AssetType::Scene); !error.IsSuccess())
    {
        return error;
    }
    SceneExpander expander(m_context.types, m_context.components, m_context.prefabs);
    std::vector<ExpandedEntity> entities;
    if (SceneError error = expander.Expand(data, false, entities); !error.IsSuccess())
    {
        return error;
    }
    if (SceneError error = SceneCreation::Check(entities, m_context.ids, {}, Mobility::Static, kNullEntity); !error.IsSuccess())
    {
        return error;
    }
    std::vector<Entity> created;
    SceneCreation::Create(m_context, entities, {}, kNullEntity, kNullEntity, &created);
    AssignOrder(m_context.world, created);
    if (roots != nullptr)
    {
        *roots = std::move(created);
    }
    return {};
}

SceneError SceneLoader::Instantiate(core::AssetId prefab, const TransformDesc& desc, Entity& root)
{
    Mobility parentMobility = Mobility::Static;
    if (desc.m_parent != kNullEntity)
    {
        const TransformComponent* const parent = m_context.world.IsAlive(desc.m_parent)
            ? m_context.world.GetRegistry().try_get<TransformComponent>(desc.m_parent)
            : nullptr;
        if (parent == nullptr)
        {
            return {SceneResult::InvalidTransform, {}, prefab};
        }
        parentMobility = parent->GetMobility();
    }

    // Its id is needed to expand, and only SceneEntityIds makes them.
    const Entity entity = m_context.world.Create();
    const SceneEntityId id = m_context.ids.GetOrCreate(entity);
    SceneExpander expander(m_context.types, m_context.components, m_context.prefabs);
    std::vector<ExpandedEntity> entities;
    SceneError error = expander.ExpandInstance(prefab, id, {}, entities);
    if (error.IsSuccess())
    {
        TransformComponent& transform = entities.front().m_transform;
        const core::TypeInfo& type = *m_context.types.Find<TransformComponent>();
        const auto set = [&type, &transform]<class T>(const char* name, const T& value)
        { *static_cast<T*>(core::PropertyPath::Find(type, &transform, name).m_value) = value; };
        set("Local", desc.m_local);
        set("Mobility", desc.m_mobility);
        set("Layer", desc.m_layer);

        error = SceneCreation::Check(entities, m_context.ids, {}, parentMobility, entity);
    }
    if (!error.IsSuccess())
    {
        m_context.world.Destroy(entity);
        return error;
    }
    SceneCreation::Create(m_context, entities, {}, desc.m_parent, entity, nullptr);
    root = entity;
    return {};
}

} // namespace reality::engine
