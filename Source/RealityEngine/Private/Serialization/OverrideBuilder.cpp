#include "Serialization/OverrideBuilder.h"

#include <RealityCore/Reflection/TypeRegistry.h>
#include <RealityCore/Reflection/ValueComparer.h>
#include <RealityCore/Serialization/ArchiveSerializer.h>
#include <RealityEngine/Serialization/ComponentType.h>

#include "Serialization/ReflectedValues.h"
#include "Serialization/UnknownValues.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <tuple>
#include <typeindex>
#include <typeinfo>

namespace reality::engine
{

namespace
{

std::vector<std::uint8_t> ToBytes(const std::vector<std::byte>& archive)
{
    std::vector<std::uint8_t> bytes(archive.size());
    if (!archive.empty())
    {
        std::memcpy(bytes.data(), archive.data(), archive.size());
    }
    return bytes;
}

} // namespace

void OverrideBuilder::AddRemovedEntity(SceneEntityId local, std::span<const PrefabOverrideData> unknown)
{
    std::vector<PrefabOverrideData> changes;
    AddUnknown(local, unknown, changes);
    PrefabOverrideData change;
    change.m_kind = PrefabOverrideKind::RemoveEntity;
    change.m_entity = local;
    changes.push_back(std::move(change));
    Append(changes);
}

SceneError OverrideBuilder::AddEntity(ExpandedEntity& expected, TransformComponent* transform,
                                      std::vector<ExpandedComponent>& components,
                                      std::span<const PrefabOverrideData> unknown)
{
    std::vector<PrefabOverrideData> changes;
    const SceneEntityId local = expected.m_local;
    if (transform != nullptr
        && !DiffStruct(*m_types.Find<TransformComponent>(), &expected.m_transform, transform, "TransformComponent",
                       {}, local, changes))
    {
        return {SceneResult::InvalidValue, expected.m_id, {}, "TransformComponent"};
    }

    // Both are sorted by the name of the type.
    auto before = expected.m_components.begin();
    auto after = components.begin();
    while (before != expected.m_components.end() || after != components.end())
    {
        const bool isRemoved = after == components.end()
            || (before != expected.m_components.end() && before->m_type->m_name < after->m_type->m_name);
        const bool isAdded = !isRemoved
            && (before == expected.m_components.end() || after->m_type->m_name < before->m_type->m_name);
        const ComponentType& type = *(isRemoved ? before->m_type : after->m_type);
        const std::string name(type.m_name);
        if (isRemoved)
        {
            changes.push_back({PrefabOverrideKind::RemoveComponent, local, name, {}, {}});
            ++before;
        }
        else if (isAdded)
        {
            const auto archive = core::ArchiveSerializer(m_types).Write(*type.m_type, after->m_value);
            if (archive.empty())
            {
                return {SceneResult::InvalidValue, expected.m_id, {}, name};
            }
            changes.push_back({PrefabOverrideKind::AddComponent, local, name, {}, ToBytes(archive)});
            CollectAssets(*type.m_type, after->m_value);
            ++after;
        }
        else
        {
            if (!DiffStruct(*type.m_type, before->m_value, after->m_value, name, {}, local, changes))
            {
                return {SceneResult::InvalidValue, expected.m_id, {}, name};
            }
            ++before;
            ++after;
        }
    }

    AddUnknown(local, unknown, changes);
    Append(changes);
    return {};
}

void OverrideBuilder::AddUnknown(SceneEntityId local, std::span<const PrefabOverrideData> unknown,
                                 std::vector<PrefabOverrideData>& changes)
{
    for (const PrefabOverrideData& change : unknown)
    {
        if (change.m_entity == local)
        {
            changes.push_back(change);
            UnknownValues::CollectAssets(m_types, change.m_value, m_dependencies);
        }
    }
}

void OverrideBuilder::Append(std::vector<PrefabOverrideData>& changes)
{
    std::ranges::sort(changes, [](const PrefabOverrideData& a, const PrefabOverrideData& b)
                      { return std::tie(a.m_kind, a.m_component, a.m_property)
                            < std::tie(b.m_kind, b.m_component, b.m_property); });
    std::ranges::move(changes, std::back_inserter(m_overrides));
}

bool OverrideBuilder::DiffStruct(const core::TypeInfo& type, void* expected, void* actual,
                                 const std::string& component, const std::string& prefix, SceneEntityId local,
                                 std::vector<PrefabOverrideData>& changes)
{
    for (const core::PropertyInfo& property : type.m_properties)
    {
        void* const before = property.GetPointer(expected);
        void* const after = property.GetPointer(actual);
        if (property.m_isDeprecated || core::ValueComparer::AreEqual(*property.m_type, before, after))
        {
            continue;
        }
        const std::string path = prefix.empty() ? property.m_name : prefix + "." + property.m_name;
        const bool isStruct = property.m_type->m_kind == core::TypeKind::Struct;
        // Also here when it is a struct: the path of an AssetId ends inside of it.
        if (!isStruct || property.m_type->m_cppType == std::type_index(typeid(core::AssetId)))
        {
            CollectAssets(*property.m_type, after);
        }
        if (isStruct)
        {
            if (!DiffStruct(*property.m_type, before, after, component, path, local, changes))
            {
                return false;
            }
            continue;
        }
        const auto archive = core::ArchiveSerializer(m_types).Write(*property.m_type, after);
        if (archive.empty())
        {
            return false;
        }
        changes.push_back({PrefabOverrideKind::SetProperty, local, component, path, ToBytes(archive)});
    }
    return true;
}

void OverrideBuilder::CollectAssets(const core::TypeInfo& type, void* value)
{
    ReflectedValues::ForEach<core::AssetId>(type, value,
                                            [this](core::AssetId& asset) { m_dependencies.push_back(asset); });
}

} // namespace reality::engine
