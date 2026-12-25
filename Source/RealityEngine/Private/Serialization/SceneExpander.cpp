#include "Serialization/SceneExpander.h"

#include <RealityCore/Assets/AssetLoadStatus.h>
#include <RealityCore/CVar/CVar.h>
#include <RealityCore/Log/Log.h>
#include <RealityCore/Reflection/PropertyPath.h>
#include <RealityCore/Reflection/TypeRegistry.h>
#include <RealityCore/Serialization/ArchiveElements.h>
#include <RealityCore/Serialization/ArchiveSerializer.h>
#include <RealityEngine/Serialization/ComponentRegistry.h>
#include <RealityEngine/Serialization/EntityReference.h>
#include <RealityEngine/Serialization/PrefabLibrary.h>
#include <RealityEngine/Serialization/SceneData.h>

#include "Scene/SceneLog.h"
#include "Serialization/ReflectedValues.h"
#include "Serialization/UnknownValues.h"

#include <algorithm>
#include <cstdint>
#include <span>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace reality::engine
{

namespace
{

core::CVar<std::int32_t> CVarMaxEntities("sys.Scene.MaxEntities", 1'000'000,
                                         "Entities of a scene with its prefabs expanded, at most.");
core::CVar<std::int32_t> CVarMaxPrefabDepth("sys.Scene.MaxPrefabDepth", 64,
                                            "Prefabs inside of prefabs, at most.");

SceneError ToError(core::ArchiveReadResult result, const std::string& component)
{
    if (result == core::ArchiveReadResult::Success)
    {
        return {};
    }
    const bool isNewer = result == core::ArchiveReadResult::NewerType
        || result == core::ArchiveReadResult::UnsupportedFormat;
    return {isNewer ? SceneResult::NewerVersion : SceneResult::InvalidFile, {}, {}, component};
}

std::span<const std::byte> AsBytes(const std::vector<std::uint8_t>& data) noexcept
{
    return std::as_bytes(std::span(data));
}

std::vector<ExpandedComponent>::iterator LowerBound(std::vector<ExpandedComponent>& components, std::string_view name)
{
    return std::ranges::lower_bound(components, name, {},
                                    [](const ExpandedComponent& component) { return component.m_type->m_name; });
}

} // namespace

SceneError SceneExpander::Expand(const SceneData& data, bool isPrefab, std::vector<ExpandedEntity>& entities)
{
    entities.clear();
    std::vector<std::vector<ExpandedComponent>> components(data.m_entities.size());
    std::vector<std::vector<UnknownComponentData>> unknown(data.m_entities.size());
    if (SceneError error = ReadComponents(data, components, unknown); !error.IsSuccess())
    {
        return error;
    }

    std::unordered_set<std::uint64_t> parents; // Ids of what can be a parent.
    std::size_t indexed = 0;
    for (std::size_t index = 0; index < data.m_entities.size(); ++index)
    {
        const SceneEntityData& source = data.m_entities[index];
        const std::size_t position = entities.size();
        if (source.m_instance == SceneEntityData::kNoInstance)
        {
            if (++m_total > static_cast<std::size_t>(std::max(CVarMaxEntities.Get(), 0)))
            {
                return {SceneResult::InvalidFile, source.m_id};
            }
            ExpandedEntity entity;
            entity.m_id = source.m_id;
            entity.m_hasTransform = source.m_hasTransform;
            entity.m_transform = source.m_transform;
            entity.m_components = std::move(components[index]);
            entity.m_unknown = std::move(unknown[index]);
            entities.push_back(std::move(entity));
        }
        else
        {
            const PrefabInstanceData& instance = data.m_instances[source.m_instance];
            if (SceneError error = ExpandInstance(instance.m_prefab, source.m_id, instance.m_overrides, entities);
                !error.IsSuccess())
            {
                return error;
            }
            entities[position].m_transform = source.m_transform;
        }

        ExpandedEntity& first = entities[position];
        first.m_parent = source.m_parent;
        for (; indexed < position; ++indexed)
        {
            if (entities[indexed].m_hasTransform)
            {
                parents.insert(entities[indexed].m_id.m_value);
            }
        }
        if (first.m_parent.m_value != 0 && !parents.contains(first.m_parent.m_value))
        {
            Warn("The parent of an added entity is no longer in its prefab: it is moved");
            first.m_parent = isPrefab && position != 0 ? entities.front().m_id : SceneEntityId{};
        }
    }

    std::unordered_set<std::uint64_t> ids;
    for (const ExpandedEntity& entity : entities)
    {
        if (!ids.insert(entity.m_id.m_value).second)
        {
            return {SceneResult::InvalidFile, entity.m_id};
        }
    }
    return {};
}

SceneError SceneExpander::ExpandInstance(core::AssetId prefab, SceneEntityId instance,
                                         const std::vector<PrefabOverrideData>& overrides,
                                         std::vector<ExpandedEntity>& entities)
{
    const SceneData* const data = m_prefabs.Find(prefab);
    if (data == nullptr)
    {
        const bool isFailed = m_prefabs.GetStatus(prefab) == core::AssetLoadStatus::Failed;
        return {isFailed ? SceneResult::PrefabFailed : SceneResult::PrefabNotReady, {}, prefab};
    }
    if (m_depth >= static_cast<std::size_t>(std::max(CVarMaxPrefabDepth.Get(), 0)))
    {
        return {SceneResult::PrefabFailed, instance, prefab};
    }

    std::vector<ExpandedEntity> inner;
    ++m_depth;
    SceneError error = Expand(*data, true, inner);
    --m_depth;
    if (!error.IsSuccess())
    {
        if (error.m_prefab.m_value == 0)
        {
            error.m_prefab = prefab;
        }
        return error;
    }

    // Ids of the prefab to those of the instance.
    std::unordered_map<std::uint64_t, SceneEntityId> ids;
    for (std::size_t index = 0; index < inner.size(); ++index)
    {
        const SceneEntityId local = inner[index].m_id;
        ids.emplace(local.m_value, index == 0 ? instance : SceneEntityId::Derive(instance, local));
    }
    const auto remap = [&ids](SceneEntityId& id)
    {
        if (const auto found = ids.find(id.m_value); found != ids.end())
        {
            id = found->second;
        }
    };
    const core::AssetId none{};
    for (ExpandedEntity& entity : inner)
    {
        entity.m_local = entity.m_id;
        entity.m_prefab = none;
        remap(entity.m_id);
        remap(entity.m_parent);
        entity.m_unknownOverrides.clear(); // Those of the prefab stay in it.
        for (UnknownComponentData& component : entity.m_unknown)
        {
            UnknownValues::ForEachId(m_types, component.m_component, remap);
        }
        for (const ExpandedComponent& component : entity.m_components)
        {
            ReflectedValues::ForEach<EntityReference>(*component.m_type->m_type, component.m_value,
                                                      [&remap](EntityReference& reference) { remap(reference.m_id); });
        }
    }
    // Those that the scene has to write again, before an entity is removed.
    std::unordered_set<std::uint64_t> locals;
    for (const ExpandedEntity& entity : inner)
    {
        locals.insert(entity.m_local.m_value);
    }
    for (const PrefabOverrideData& change : overrides)
    {
        if (change.m_kind != PrefabOverrideKind::RemoveEntity && change.m_component != "TransformComponent"
            && m_components.Find(change.m_component) == nullptr && locals.contains(change.m_entity.m_value))
        {
            inner.front().m_unknownOverrides.push_back(change);
        }
    }
    if (SceneError applied = ApplyOverrides(overrides, inner); !applied.IsSuccess())
    {
        applied.m_prefab = prefab;
        return applied;
    }

    const std::size_t base = entities.size();
    inner.front().m_prefab = prefab;
    for (ExpandedEntity& entity : inner)
    {
        entity.m_instance = base;
        entities.push_back(std::move(entity));
    }
    return {};
}

SceneError SceneExpander::ReadComponents(const SceneData& data,
                                         std::vector<std::vector<ExpandedComponent>>& components,
                                         std::vector<std::vector<UnknownComponentData>>& unknown)
{
    const core::ArchiveSerializer serializer(m_types);
    for (const ComponentTableData& table : data.m_components)
    {
        const ComponentType* const type = m_components.Find(table.m_type);
        if (type == nullptr)
        {
            Warn("Components of the type " + table.m_type + ", which is not registered, are kept as they are");
            const auto archives = core::ArchiveElements::Split(AsBytes(table.m_components));
            if (!archives || archives->size() != table.m_entities.size())
            {
                return {SceneResult::InvalidFile, {}, {}, table.m_type};
            }
            for (std::size_t index = 0; index < table.m_entities.size(); ++index)
            {
                const std::vector<std::byte>& archive = (*archives)[index];
                const auto* const bytes = reinterpret_cast<const std::uint8_t*>(archive.data());
                unknown[table.m_entities[index]].push_back({table.m_type, {bytes, bytes + archive.size()}});
            }
            continue;
        }
        const std::shared_ptr<void> array = type->m_makeArray();
        const core::ArchiveReadResult result =
            serializer.Read(AsBytes(table.m_components), *type->m_arrayType, array.get());
        if (SceneError error = ToError(result, table.m_type); !error.IsSuccess())
        {
            return error;
        }
        const core::ArrayAccess& access = type->m_arrayType->m_array;
        if (access.m_getSize(array.get()) != table.m_entities.size())
        {
            return {SceneResult::InvalidFile, {}, {}, table.m_type};
        }
        for (std::size_t index = 0; index < table.m_entities.size(); ++index)
        {
            // Each one keeps the array alive.
            components[table.m_entities[index]].push_back(
                {type, array, access.m_getElement(array.get(), index)});
        }
    }
    return {};
}

SceneError SceneExpander::ApplyOverrides(const std::vector<PrefabOverrideData>& overrides,
                                         std::vector<ExpandedEntity>& entities)
{
    std::unordered_map<std::uint64_t, std::size_t> locals;
    for (std::size_t index = 0; index < entities.size(); ++index)
    {
        locals.emplace(entities[index].m_local.m_value, index);
    }

    std::unordered_set<std::uint64_t> removed; // Ids of the instance.
    for (const PrefabOverrideData& change : overrides)
    {
        const auto found = locals.find(change.m_entity.m_value);
        if (found == locals.end())
        {
            Warn("An override of an entity that is no longer in its prefab is skipped");
            continue;
        }
        if (change.m_kind == PrefabOverrideKind::RemoveEntity)
        {
            if (found->second == 0)
            {
                Warn("The root of a prefab cannot be removed: the override is skipped");
                continue;
            }
            removed.insert(entities[found->second].m_id.m_value);
        }
        else if (SceneError error = ApplyOverride(change, entities[found->second]); !error.IsSuccess())
        {
            return error;
        }
    }

    if (!removed.empty())
    {
        // Parents come before children, so one pass reaches all the descendants.
        std::erase_if(entities,
                      [&removed](const ExpandedEntity& entity)
                      {
                          if (removed.contains(entity.m_id.m_value))
                          {
                              return true;
                          }
                          if (entity.m_parent.m_value != 0 && removed.contains(entity.m_parent.m_value))
                          {
                              removed.insert(entity.m_id.m_value);
                              return true;
                          }
                          return false;
                      });
    }
    return {};
}

SceneError SceneExpander::ApplyOverride(const PrefabOverrideData& change, ExpandedEntity& entity)
{
    const core::TypeInfo* type = nullptr;
    void* object = nullptr;
    const ComponentType* component = nullptr;
    if (change.m_component == "TransformComponent")
    {
        // The one of the root is in SceneEntityData, which replaces it whole.
        if (!entity.m_hasTransform)
        {
            Warn("An override of a transform that the prefab no longer has is skipped");
            return {};
        }
        type = m_types.Find<TransformComponent>();
        object = &entity.m_transform;
    }
    else
    {
        component = m_components.Find(change.m_component);
        if (component == nullptr)
        {
            Warn("Overrides of the component " + change.m_component + ", which is not registered, are not applied");
            if (change.m_kind == PrefabOverrideKind::RemoveComponent)
            {
                std::erase_if(entity.m_unknown, [&change](const UnknownComponentData& data)
                              { return data.m_type == change.m_component; });
            }
            return {};
        }
        type = component->m_type;
    }

    const auto position = component != nullptr ? LowerBound(entity.m_components, change.m_component)
                                               : entity.m_components.end();
    const bool hasComponent = position != entity.m_components.end() && position->m_type == component;
    const core::ArchiveSerializer serializer(m_types);
    switch (change.m_kind)
    {
    case PrefabOverrideKind::AddComponent:
    {
        ExpandedComponent added = ReflectedValues::Make(*component);
        const core::ArchiveReadResult result = serializer.Read(AsBytes(change.m_value), *type, added.m_value);
        if (SceneError error = ToError(result, change.m_component); !error.IsSuccess())
        {
            return error;
        }
        if (hasComponent)
        {
            *position = std::move(added); // The prefab has it now: the instance keeps its own.
        }
        else
        {
            entity.m_components.insert(position, std::move(added));
        }
        return {};
    }
    case PrefabOverrideKind::RemoveComponent:
        if (hasComponent)
        {
            entity.m_components.erase(position);
        }
        else
        {
            Warn("An override removes the component " + change.m_component + ", which the prefab no longer has");
        }
        return {};
    case PrefabOverrideKind::SetProperty:
    {
        if (component != nullptr)
        {
            if (!hasComponent)
            {
                Warn("An override of the component " + change.m_component
                     + ", which the prefab no longer has, is skipped");
                return {};
            }
            object = position->m_value;
        }
        const core::PropertyTarget target = core::PropertyPath::Find(*type, object, change.m_property);
        if (target.m_type == nullptr)
        {
            Warn("An override of " + change.m_component + "." + change.m_property
                 + ", which no longer exists, is skipped");
            return {};
        }
        // Read apart, so that a value of another type leaves the one of the prefab.
        const core::ArchiveReadResult result =
            serializer.Read(AsBytes(change.m_value), *target.m_type, target.m_value);
        if (result == core::ArchiveReadResult::WrongRootType)
        {
            Warn("The type of " + change.m_component + "." + change.m_property
                 + " has changed: the override is skipped");
            return {};
        }
        return ToError(result, change.m_component);
    }
    case PrefabOverrideKind::RemoveEntity: break;
    }
    return {};
}

void SceneExpander::Warn(const std::string& message)
{
    if (m_warnings.insert(message).second)
    {
        REALITY_LOG(LogScene, Warning, "{}", message);
    }
}

} // namespace reality::engine
