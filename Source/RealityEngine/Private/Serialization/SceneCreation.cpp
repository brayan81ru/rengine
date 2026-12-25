#include "Serialization/SceneCreation.h"

#include <RealityCore/Reflection/TypeRegistry.h>
#include <RealityEngine/Scene/World.h>
#include <RealityEngine/Serialization/ComponentRegistry.h>
#include <RealityEngine/Serialization/PrefabInstanceComponent.h>
#include <RealityEngine/Serialization/PrefabMemberComponent.h>
#include <RealityEngine/Serialization/SceneEntityIds.h>
#include <RealityEngine/Serialization/UnknownDataComponent.h>
#include <RealityEngine/Transform/TagComponent.h>

#include <cmath>
#include <cstddef>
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

} // namespace

SceneError SceneCreation::Check(const std::vector<ExpandedEntity>& entities, const SceneEntityIds& ids,
                                std::unordered_map<std::uint64_t, Mobility> mobilities, Mobility parent, Entity first)
{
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

void SceneCreation::Create(const SceneContext& context, std::vector<ExpandedEntity>& entities,
                           std::unordered_map<std::uint64_t, Entity> parents, Entity parent, Entity first,
                           std::vector<Entity>* roots)
{
    const core::TypeInfo* const tags = context.types.Find<TagComponent>();
    Registry& registry = context.world.GetRegistry();
    std::vector<Entity> created;
    created.reserve(entities.size());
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
        parents.emplace(source.m_id.m_value, entity);
        if (!exists)
        {
            context.ids.Assign(entity, source.m_id);
        }
        if (source.m_hasTransform)
        {
            const auto found = parents.find(source.m_parent.m_value);
            const TransformDesc desc{.m_local = source.m_transform.GetLocal(),
                                     .m_parent = found != parents.end() ? found->second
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
        if (!source.m_unknown.empty() || !source.m_unknownOverrides.empty())
        {
            registry.emplace<UnknownDataComponent>(entity, std::move(source.m_unknown),
                                                   std::move(source.m_unknownOverrides));
        }
    }
}

} // namespace reality::engine
