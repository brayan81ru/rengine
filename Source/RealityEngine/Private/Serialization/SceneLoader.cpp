#include <RealityEngine/Serialization/SceneLoader.h>

#include <RealityCore/Reflection/PropertyPath.h>
#include <RealityCore/Reflection/TypeRegistry.h>
#include <RealityEngine/Scene/World.h>
#include <RealityEngine/Serialization/ComponentRegistry.h>
#include <RealityEngine/Serialization/PrefabInstanceComponent.h>
#include <RealityEngine/Serialization/PrefabMemberComponent.h>
#include <RealityEngine/Serialization/SceneData.h>
#include <RealityEngine/Serialization/SceneEntityIds.h>
#include <RealityEngine/Transform/TagComponent.h>

#include "Serialization/SceneDataValidator.h"
#include "Serialization/SceneExpander.h"

#include <cmath>
#include <cstddef>
#include <string_view>
#include <unordered_map>
#include <utility>

namespace reality::engine
{

namespace
{

// The same as TransformHierarchy, which asserts it.
constexpr double kNormalizationTolerance = 1.0e-5;

bool IsFinite(const glm::dvec3& value) noexcept
{
    return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
}

bool IsValid(const TransformComponent& transform) noexcept
{
    const core::WorldTransform& local = transform.GetLocal();
    const glm::dquat& rotation = local.m_rotation;
    const double length =
        rotation.x * rotation.x + rotation.y * rotation.y + rotation.z * rotation.z + rotation.w * rotation.w;
    // A length that is not finite fails the comparison too.
    return IsFinite(local.m_position) && IsFinite(local.m_scale) && std::abs(length - 1.0) <= kNormalizationTolerance
        && transform.GetMobility() <= Mobility::Movable && transform.GetLayer() < LayerMask::kLayerCount;
}

// TagComponent keeps its tags sorted and unique, and reflection writes around that.
void Normalize(const ExpandedComponent& component, const core::TypeInfo* tags)
{
    if (component.m_type->m_type != tags)
    {
        return;
    }
    auto& loaded = *static_cast<TagComponent*>(component.m_value);
    TagComponent sorted;
    for (const Tag tag : loaded.GetTags())
    {
        sorted.Add(tag);
    }
    loaded = std::move(sorted);
}

// Everything that could fail when creating, so that the World is only touched when nothing can.
// parent: the mobility that the parent of the first entity has, outside of them. first: the entity of the first one, if
// it already exists with its id.
SceneError Check(const std::vector<ExpandedEntity>& entities, const SceneEntityIds& ids, Mobility parent,
                 Entity first)
{
    std::unordered_map<std::uint64_t, Mobility> mobilities;
    for (const ExpandedEntity& entity : entities)
    {
        const bool isFirst = &entity == &entities.front();
        if (const Entity other = ids.Find(entity.m_id); other != kNullEntity && !(isFirst && other == first))
        {
            return {SceneResult::DuplicateId, entity.m_id};
        }
        if (!entity.m_hasTransform)
        {
            continue;
        }
        const Mobility mobility = entity.m_transform.GetMobility();
        const auto found = mobilities.find(entity.m_parent.m_value);
        const Mobility minimum = found != mobilities.end() ? found->second : isFirst ? parent : Mobility::Static;
        if (!IsValid(entity.m_transform) || mobility < minimum)
        {
            return {SceneResult::InvalidTransform, entity.m_id};
        }
        mobilities.emplace(entity.m_id.m_value, mobility);
    }
    return {};
}

// parent: of the first entity, if it is not one of them. first: the entity of the first one, if it already exists,
// with its id.
void Create(const SceneContext& context, std::vector<ExpandedEntity>& entities, Entity parent, Entity first,
            std::vector<Entity>* roots)
{
    const core::TypeInfo* const tags = context.types.Find<TagComponent>();
    Registry& registry = context.world.GetRegistry();
    std::vector<Entity> created;
    created.reserve(entities.size());
    std::unordered_map<std::uint64_t, Entity> byId;
    if (roots != nullptr)
    {
        roots->clear();
    }
    for (std::size_t index = 0; index < entities.size(); ++index)
    {
        ExpandedEntity& source = entities[index];
        const bool exists = index == 0 && first != kNullEntity;
        const Entity entity = exists ? first : context.world.Create();
        created.push_back(entity);
        byId.emplace(source.m_id.m_value, entity);
        if (!exists)
        {
            context.ids.Assign(entity, source.m_id);
        }
        if (source.m_hasTransform)
        {
            const auto found = byId.find(source.m_parent.m_value);
            const TransformDesc desc{.m_local = source.m_transform.GetLocal(),
                                     .m_parent = found != byId.end() ? found->second
                                         : index == 0                ? parent
                                                                     : kNullEntity,
                                     .m_mobility = source.m_transform.GetMobility(),
                                     .m_layer = source.m_transform.GetLayer()};
            static_cast<void>(context.world.GetTransforms().Add(entity, desc)); // Checked before.
        }
        if (roots != nullptr && source.m_parent.m_value == 0)
        {
            roots->push_back(entity);
        }
        if (source.m_instance != ExpandedEntity::kNoInstance)
        {
            registry.emplace<PrefabMemberComponent>(entity, created[source.m_instance], source.m_local);
        }
        if (source.m_prefab.m_value != 0)
        {
            registry.emplace<PrefabInstanceComponent>(entity, source.m_prefab);
        }
        for (const ExpandedComponent& component : source.m_components)
        {
            Normalize(component, tags);
            component.m_type->m_set(registry, entity, component.m_value);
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
    if (SceneError error = Check(entities, m_context.ids, Mobility::Static, kNullEntity); !error.IsSuccess())
    {
        return error;
    }
    Create(m_context, entities, kNullEntity, kNullEntity, roots);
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

        error = Check(entities, m_context.ids, parentMobility, entity);
    }
    if (!error.IsSuccess())
    {
        m_context.world.Destroy(entity);
        return error;
    }
    Create(m_context, entities, desc.m_parent, entity, nullptr);
    root = entity;
    return {};
}

} // namespace reality::engine
