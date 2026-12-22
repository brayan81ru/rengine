#include "Serialization/SceneDataValidator.h"

#include <RealityCore/Reflection/ValueComparer.h>
#include <RealityEngine/Serialization/SceneData.h>

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <tuple>
#include <unordered_map>
#include <unordered_set>

namespace reality::engine
{

namespace
{

constexpr std::string_view kTransform = "TransformComponent";

SceneError Invalid(SceneEntityId entity = {}, core::AssetId prefab = {})
{
    return SceneError{SceneResult::InvalidFile, entity, prefab};
}

bool IsDefault(const TransformComponent& transform)
{
    const TransformComponent defaults;
    const core::WorldTransform& a = transform.GetLocal();
    const core::WorldTransform& b = defaults.GetLocal();
    return a.m_position == b.m_position && a.m_rotation == b.m_rotation && a.m_scale == b.m_scale
        && transform.GetMobility() == defaults.GetMobility() && transform.GetLayer() == defaults.GetLayer();
}

bool IsValidOverride(const PrefabOverrideData& change)
{
    if (change.m_kind > PrefabOverrideKind::RemoveEntity || change.m_entity.m_value == 0)
    {
        return false;
    }
    const bool hasComponent = change.m_kind != PrefabOverrideKind::RemoveEntity;
    const bool hasProperty = change.m_kind == PrefabOverrideKind::SetProperty;
    const bool hasValue = hasProperty || change.m_kind == PrefabOverrideKind::AddComponent;
    const bool isTransformAllowed = change.m_kind == PrefabOverrideKind::SetProperty;
    return change.m_component.empty() != hasComponent && change.m_property.empty() != hasProperty
        && change.m_value.empty() != hasValue && (isTransformAllowed || change.m_component != kTransform);
}

// Those of each entity together, and then by kind, component and property, without repetitions.
bool AreOverridesSorted(const std::vector<PrefabOverrideData>& overrides)
{
    std::unordered_set<std::uint64_t> entities;
    const PrefabOverrideData* previous = nullptr;
    for (const PrefabOverrideData& change : overrides)
    {
        if (!IsValidOverride(change))
        {
            return false;
        }
        if (previous == nullptr || previous->m_entity != change.m_entity)
        {
            if (!entities.insert(change.m_entity.m_value).second)
            {
                return false;
            }
        }
        else if (std::tie(previous->m_kind, previous->m_component, previous->m_property)
                 >= std::tie(change.m_kind, change.m_component, change.m_property))
        {
            return false;
        }
        previous = &change;
    }
    return true;
}

} // namespace

SceneError SceneDataValidator::Check(const SceneData& data, core::AssetType type)
{
    std::unordered_map<std::uint64_t, std::size_t> positions;
    for (std::size_t index = 0; index < data.m_entities.size(); ++index)
    {
        const SceneEntityData& entity = data.m_entities[index];
        if (entity.m_id.m_value == 0 || !positions.try_emplace(entity.m_id.m_value, index).second)
        {
            return Invalid(entity.m_id);
        }
    }

    std::size_t instances = 0;
    for (std::size_t index = 0; index < data.m_entities.size(); ++index)
    {
        const SceneEntityData& entity = data.m_entities[index];
        if (entity.m_instance != SceneEntityData::kNoInstance)
        {
            // Each one once, in the order of the entities.
            if (entity.m_instance != instances || instances >= data.m_instances.size() || !entity.m_hasTransform)
            {
                return Invalid(entity.m_id);
            }
        }
        if (!entity.m_hasTransform && (entity.m_parent.m_value != 0 || !IsDefault(entity.m_transform)))
        {
            return Invalid(entity.m_id);
        }
        if (entity.m_parent.m_value != 0)
        {
            const auto parent = positions.find(entity.m_parent.m_value);
            // Outside of the list it can only be an entity of an instance that comes before.
            const bool isValid = parent != positions.end()
                ? parent->second < index && data.m_entities[parent->second].m_hasTransform
                : instances != 0;
            if (!isValid)
            {
                return Invalid(entity.m_id);
            }
        }
        instances += entity.m_instance != SceneEntityData::kNoInstance ? 1 : 0;
    }
    if (instances != data.m_instances.size())
    {
        return Invalid();
    }

    if (type == core::AssetType::Prefab)
    {
        if (data.m_entities.empty() || !data.m_entities.front().m_hasTransform
            || data.m_entities.front().m_parent.m_value != 0)
        {
            return Invalid();
        }
        for (std::size_t index = 1; index < data.m_entities.size(); ++index)
        {
            const SceneEntityData& entity = data.m_entities[index];
            if (entity.m_hasTransform && entity.m_parent.m_value == 0)
            {
                return Invalid(entity.m_id);
            }
        }
    }

    const std::string* previous = nullptr;
    for (const ComponentTableData& table : data.m_components)
    {
        if (table.m_type.empty() || (previous != nullptr && *previous >= table.m_type) || table.m_entities.empty()
            || table.m_components.empty())
        {
            return Invalid();
        }
        previous = &table.m_type;
        std::int64_t last = -1;
        for (const std::uint32_t entity : table.m_entities)
        {
            if (static_cast<std::int64_t>(entity) <= last || entity >= data.m_entities.size()
                || data.m_entities[entity].m_instance != SceneEntityData::kNoInstance)
            {
                return Invalid();
            }
            last = entity;
        }
    }

    for (const PrefabInstanceData& instance : data.m_instances)
    {
        if (instance.m_prefab.m_value == 0 || !AreOverridesSorted(instance.m_overrides))
        {
            return Invalid({}, instance.m_prefab);
        }
    }
    return {};
}

} // namespace reality::engine
