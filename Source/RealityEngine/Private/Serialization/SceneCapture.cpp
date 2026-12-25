#include "Serialization/SceneCapture.h"

#include <RealityCore/Log/Log.h>
#include <RealityCore/Serialization/ArchiveElements.h>
#include <RealityCore/Serialization/ArchiveSerializer.h>
#include <RealityEngine/Scene/World.h>
#include <RealityEngine/Serialization/ComponentRegistry.h>
#include <RealityEngine/Serialization/EntityReference.h>
#include <RealityEngine/Serialization/PrefabInstanceComponent.h>
#include <RealityEngine/Serialization/PrefabMemberComponent.h>
#include <RealityEngine/Serialization/SceneEntityIds.h>
#include <RealityEngine/Serialization/UnknownDataComponent.h>
#include <RealityEngine/Transform/HierarchyComponent.h>
#include <RealityEngine/Transform/SiblingOrder.h>

#include "Scene/SceneLog.h"
#include "Serialization/OverrideBuilder.h"
#include "Serialization/ReflectedValues.h"
#include "Serialization/SceneExpander.h"
#include "Serialization/UnknownValues.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <map>
#include <ranges>

namespace reality::engine
{

SceneError SceneCapture::Run(Entity root, SceneData& data)
{
    m_isPrefab = root != kNullEntity;
    Gather(root);
    for (const Entity entity : m_entities)
    {
        m_context.ids.GetOrCreate(entity);
    }
    if (SceneError error = FindInstances(); !error.IsSuccess())
    {
        return error;
    }
    if (SceneError error = CopyComponents(m_isPrefab); !error.IsSuccess())
    {
        return error;
    }

    std::vector<Entity> roots;
    if (m_isPrefab)
    {
        roots.push_back(root);
    }
    else
    {
        roots = SiblingOrder::GetRoots(m_context.world, m_context.ids);
        std::erase_if(roots, [this](Entity entity) { return IsMember(entity); });
    }
    return Write(roots, data);
}

SceneError SceneCapture::RunFragment(std::vector<Entity> entities, std::span<const Entity> roots, SceneData& data)
{
    m_entities = std::move(entities);
    m_saved.insert(m_entities.begin(), m_entities.end());
    if (SceneError error = CopyComponents(false); !error.IsSuccess())
    {
        return error;
    }
    return Write(roots, data);
}

// Parents before children and siblings in their order.
SceneError SceneCapture::Write(std::span<const Entity> roots, SceneData& data)
{
    const Registry& registry = m_context.world.GetRegistry();
    std::vector<Entity> stack(roots.rbegin(), roots.rend());
    std::vector<Entity> children;
    while (!stack.empty())
    {
        const Entity entity = stack.back();
        stack.pop_back();
        // Members are not written: their instance stands for them. What hangs from them may be.
        if (!IsMember(entity))
        {
            if (SceneError error = Emit(entity, data); !error.IsSuccess())
            {
                return error;
            }
        }
        children.clear();
        if (const HierarchyComponent* const links = registry.try_get<HierarchyComponent>(entity))
        {
            for (Entity child = links->GetFirstChild(); child != kNullEntity;
                 child = registry.get<HierarchyComponent>(child).GetNextSibling())
            {
                children.push_back(child);
            }
        }
        stack.insert(stack.end(), children.rbegin(), children.rend());
    }

    for (const ComponentType& type : m_context.components.GetAll())
    {
        ComponentTableData table;
        const std::shared_ptr<void> array = type.m_makeArray();
        std::vector<void*> values;
        for (std::size_t index = 0; index < m_emitted.size(); ++index)
        {
            if (m_instances.contains(m_emitted[index]))
            {
                continue;
            }
            for (const ExpandedComponent& component : m_components.at(m_emitted[index]))
            {
                if (component.m_type == &type)
                {
                    table.m_entities.push_back(static_cast<std::uint32_t>(index));
                    values.push_back(component.m_value);
                }
            }
        }
        if (values.empty())
        {
            continue;
        }
        // The values are moved into one array through the archive of each one, which is what would be stored.
        const core::ArchiveSerializer serializer(m_context.types);
        const core::ArrayAccess& access = type.m_arrayType->m_array;
        access.m_resize(array.get(), values.size());
        for (std::size_t index = 0; index < values.size(); ++index)
        {
            const std::vector<std::byte> bytes = serializer.Write(*type.m_type, values[index]);
            if (bytes.empty()
                || serializer.Read(bytes, *type.m_type, access.m_getElement(array.get(), index))
                    != core::ArchiveReadResult::Success)
            {
                return {SceneResult::InvalidValue, {}, {}, std::string(type.m_name)};
            }
            ReflectedValues::ForEach<core::AssetId>(
                *type.m_type, values[index],
                [&data](core::AssetId& asset) { data.m_dependencies.push_back(asset); });
        }
        const std::vector<std::byte> archive = serializer.Write(*type.m_arrayType, array.get());
        if (archive.empty())
        {
            return {SceneResult::InvalidValue, {}, {}, std::string(type.m_name)};
        }
        table.m_type = type.m_name;
        table.m_components.resize(archive.size());
        std::memcpy(table.m_components.data(), archive.data(), archive.size());
        data.m_components.push_back(std::move(table));
    }
    if (SceneError error = WriteUnknown(data); !error.IsSuccess())
    {
        return error;
    }

    std::ranges::sort(data.m_dependencies);
    data.m_dependencies.erase(std::unique(data.m_dependencies.begin(), data.m_dependencies.end()),
                              data.m_dependencies.end());
    std::erase(data.m_dependencies, core::AssetId{});
    return {};
}

SceneError SceneCapture::WriteUnknown(SceneData& data)
{
    struct Table
    {
        std::vector<std::uint32_t> entities;
        std::vector<core::ArchiveElementRef> elements;
    };

    const Registry& registry = m_context.world.GetRegistry();
    std::map<std::string_view, Table> tables;
    for (std::size_t index = 0; index < m_emitted.size(); ++index)
    {
        const UnknownDataComponent* const unknown = registry.try_get<UnknownDataComponent>(m_emitted[index]);
        if (unknown == nullptr || m_instances.contains(m_emitted[index]))
        {
            continue;
        }
        for (const UnknownComponentData& component : unknown->m_components)
        {
            Table& table = tables[component.m_type];
            table.entities.push_back(static_cast<std::uint32_t>(index));
            table.elements.push_back({std::as_bytes(std::span(component.m_component)), 0});
        }
    }

    std::unordered_set<std::uint64_t> ids; // Those of a prefab: nothing else can be referred to.
    if (m_isPrefab)
    {
        for (const Entity entity : m_entities)
        {
            ids.insert(m_context.ids.Get(entity).m_value);
        }
    }
    for (auto& [name, table] : tables)
    {
        const auto position = std::ranges::lower_bound(data.m_components, name, {},
                                                       [](const ComponentTableData& other)
                                                       { return std::string_view(other.m_type); });
        const std::vector<std::byte> archive = core::ArchiveElements::Gather(table.elements);
        if (archive.empty() || (position != data.m_components.end() && position->m_type == name))
        {
            return {SceneResult::UnknownComponentConflict, {}, {}, std::string(name)};
        }
        ComponentTableData written{std::string(name), std::move(table.entities), {}};
        written.m_components.resize(archive.size());
        std::memcpy(written.m_components.data(), archive.data(), archive.size());
        if (m_isPrefab)
        {
            UnknownValues::ForEachId(m_context.types, written.m_components,
                                     [&ids](SceneEntityId& id)
                                     {
                                         if (!ids.contains(id.m_value))
                                         {
                                             id = {};
                                         }
                                     });
        }
        UnknownValues::CollectAssets(m_context.types, written.m_components, data.m_dependencies);
        data.m_components.insert(position, std::move(written));
    }
    return {};
}

void SceneCapture::Gather(Entity root)
{
    const Registry& registry = m_context.world.GetRegistry();
    if (root == kNullEntity)
    {
        for (const auto [entity] : m_context.world.GetRegistry().storage<Entity>().each())
        {
            m_entities.push_back(entity);
        }
        // The storage goes backwards: new ids are given in the order of creation.
        std::ranges::reverse(m_entities);
        m_saved.insert(m_entities.begin(), m_entities.end());
        return;
    }

    m_entities.push_back(root);
    for (std::size_t index = 0; index < m_entities.size(); ++index)
    {
        for (Entity child = registry.get<HierarchyComponent>(m_entities[index]).GetFirstChild(); child != kNullEntity;
             child = registry.get<HierarchyComponent>(child).GetNextSibling())
        {
            m_entities.push_back(child);
        }
    }
    m_saved.insert(m_entities.begin(), m_entities.end());
    // The members without transform hang from nothing.
    for (const auto [entity, member] : m_context.world.GetRegistry().view<PrefabMemberComponent>().each())
    {
        if (m_saved.contains(member.m_instance) && !registry.all_of<TransformComponent>(entity)
            && m_saved.insert(entity).second)
        {
            m_entities.push_back(entity);
        }
    }
}

SceneError SceneCapture::FindInstances()
{
    const Registry& registry = m_context.world.GetRegistry();
    SceneExpander expander(m_context.types, m_context.components, m_context.prefabs);
    std::unordered_map<Entity, std::unordered_map<std::uint64_t, std::size_t>> locals;
    for (const Entity entity : m_entities)
    {
        const PrefabInstanceComponent* const link = registry.try_get<PrefabInstanceComponent>(entity);
        if (link == nullptr)
        {
            continue;
        }
        Instance& instance = m_instances[entity];
        const SceneEntityId id = m_context.ids.Get(entity);
        if (SceneError error = expander.ExpandInstance(link->m_prefab, id, {}, instance.expected); !error.IsSuccess())
        {
            error.m_entity = id;
            return error;
        }
        instance.actual.assign(instance.expected.size(), kNullEntity);
        instance.actual.front() = entity;
        for (std::size_t index = 1; index < instance.expected.size(); ++index)
        {
            locals[entity].emplace(instance.expected[index].m_local.m_value, index);
        }
        m_members.emplace(entity, Member{entity, 0});
    }

    for (const auto [entity, member] : m_context.world.GetRegistry().view<PrefabMemberComponent>().each())
    {
        const auto found = m_instances.find(member.m_instance);
        if (found == m_instances.end() || entity == member.m_instance)
        {
            continue;
        }
        const auto& indices = locals[member.m_instance];
        const auto index = indices.find(member.m_local.m_value);
        // What the prefab no longer has is saved as an entity that was added.
        if (index == indices.end() || found->second.actual[index->second] != kNullEntity)
        {
            continue;
        }
        if (!m_saved.contains(entity))
        {
            return {SceneResult::UnsupportedPrefabChange, m_context.ids.GetOrCreate(entity)};
        }
        found->second.actual[index->second] = entity;
        m_members.emplace(entity, Member{member.m_instance, index->second});
    }

    // In the order of the entities, so that the error is the same in every run.
    for (const Entity entity : m_entities)
    {
        if (const auto found = m_instances.find(entity); found != m_instances.end())
        {
            if (SceneError error = CheckStructure(found->second, entity); !error.IsSuccess())
            {
                return error;
            }
        }
    }
    return {};
}

SceneError SceneCapture::CheckStructure(const Instance& instance, Entity root) const
{
    const Registry& registry = m_context.world.GetRegistry();
    std::unordered_map<std::uint64_t, std::size_t> indices;
    for (std::size_t index = 0; index < instance.expected.size(); ++index)
    {
        indices.emplace(instance.expected[index].m_id.m_value, index);
    }
    for (std::size_t index = 0; index < instance.expected.size(); ++index)
    {
        const Entity entity = instance.actual[index];
        if (entity == kNullEntity)
        {
            continue;
        }
        const ExpandedEntity& expected = instance.expected[index];
        const SceneError changed{SceneResult::UnsupportedPrefabChange, m_context.ids.Get(entity)};
        if (registry.all_of<TransformComponent>(entity) != expected.m_hasTransform)
        {
            return changed;
        }
        if (!expected.m_hasTransform)
        {
            continue;
        }
        if (index != 0)
        {
            const auto parent = indices.find(expected.m_parent.m_value);
            if (parent == indices.end() || GetParent(entity) != instance.actual[parent->second]
                || instance.actual[parent->second] == kNullEntity)
            {
                return changed;
            }
        }
        // The members first and in the order of the prefab, then what was added.
        std::size_t last = 0;
        bool hasOthers = false;
        for (Entity child = registry.get<HierarchyComponent>(entity).GetFirstChild(); child != kNullEntity;
             child = registry.get<HierarchyComponent>(child).GetNextSibling())
        {
            const auto member = m_members.find(child);
            if (member == m_members.end() || member->second.instance != root)
            {
                hasOthers = true;
                continue;
            }
            if (hasOthers || member->second.index < last)
            {
                return {SceneResult::UnsupportedPrefabChange, m_context.ids.Get(child)};
            }
            last = member->second.index;
        }
    }
    return {};
}

SceneError SceneCapture::CopyComponents(bool isPrefab)
{
    const Registry& registry = m_context.world.GetRegistry();
    std::unordered_set<std::uint64_t> ids;
    for (const Entity entity : m_entities)
    {
        ids.insert(m_context.ids.Get(entity).m_value);
    }
    std::size_t outside = 0;
    for (const Entity entity : m_entities)
    {
        std::vector<ExpandedComponent>& components = m_components[entity];
        for (const ComponentType& type : m_context.components.GetAll())
        {
            const void* const value = type.m_getConst(registry, entity);
            if (value == nullptr)
            {
                continue;
            }
            std::optional<ExpandedComponent> copy = ReflectedValues::Copy(m_context.types, type, value);
            if (!copy)
            {
                return {SceneResult::InvalidValue, m_context.ids.Get(entity), {}, std::string(type.m_name)};
            }
            if (isPrefab)
            {
                ReflectedValues::ForEach<EntityReference>(*type.m_type, copy->m_value,
                                                          [&ids, &outside](EntityReference& reference)
                                                          {
                                                              if (reference.m_id.m_value != 0
                                                                  && !ids.contains(reference.m_id.m_value))
                                                              {
                                                                  reference = {};
                                                                  ++outside;
                                                              }
                                                          });
            }
            components.push_back(std::move(*copy));
        }
    }
    if (outside != 0)
    {
        REALITY_LOG(LogScene, Warning, "{} references to entities outside of the prefab are left empty", outside);
    }
    return {};
}

SceneError SceneCapture::Emit(Entity entity, SceneData& data)
{
    const Registry& registry = m_context.world.GetRegistry();
    SceneEntityData saved;
    saved.m_id = m_context.ids.Get(entity);
    if (const Entity parent = GetParent(entity); parent != kNullEntity && m_saved.contains(parent))
    {
        saved.m_parent = m_context.ids.Get(parent);
    }
    if (const TransformComponent* const transform = registry.try_get<TransformComponent>(entity))
    {
        saved.m_hasTransform = true;
        saved.m_transform = *transform;
    }

    if (const auto found = m_instances.find(entity); found != m_instances.end())
    {
        Instance& instance = found->second;
        const core::AssetId prefab = registry.get<PrefabInstanceComponent>(entity).m_prefab;
        saved.m_instance = static_cast<std::uint32_t>(data.m_instances.size());
        PrefabInstanceData record{prefab, {}};
        OverrideBuilder builder(m_context.types, record.m_overrides, data.m_dependencies);
        std::span<const PrefabOverrideData> unknown;
        if (const UnknownDataComponent* const kept = registry.try_get<UnknownDataComponent>(entity))
        {
            unknown = kept->m_overrides;
        }
        std::unordered_set<std::uint64_t> gone; // Ids, to leave out the descendants of what was removed.
        for (std::size_t index = 0; index < instance.expected.size(); ++index)
        {
            ExpandedEntity& expected = instance.expected[index];
            const Entity actual = instance.actual[index];
            if (actual == kNullEntity)
            {
                if (!gone.contains(expected.m_parent.m_value))
                {
                    builder.AddRemovedEntity(expected.m_local, unknown);
                }
                gone.insert(expected.m_id.m_value);
                continue;
            }
            TransformComponent transform;
            const bool compareTransform = index != 0 && expected.m_hasTransform;
            if (compareTransform)
            {
                transform = registry.get<TransformComponent>(actual);
            }
            if (SceneError error = builder.AddEntity(expected, compareTransform ? &transform : nullptr,
                                                     m_components.at(actual), unknown);
                !error.IsSuccess())
            {
                error.m_prefab = prefab;
                return error;
            }
        }
        data.m_dependencies.push_back(prefab);
        data.m_instances.push_back(std::move(record));
    }
    m_emitted.push_back(entity);
    data.m_entities.push_back(std::move(saved));
    return {};
}

bool SceneCapture::IsMember(Entity entity) const
{
    const auto found = m_members.find(entity);
    return found != m_members.end() && found->second.instance != entity;
}

Entity SceneCapture::GetParent(Entity entity) const
{
    const HierarchyComponent* const links = m_context.world.GetRegistry().try_get<HierarchyComponent>(entity);
    return links != nullptr ? links->GetParent() : kNullEntity;
}

} // namespace reality::engine
