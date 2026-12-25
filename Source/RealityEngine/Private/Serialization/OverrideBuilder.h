#pragma once

#include <RealityCore/Formats/AssetId.h>
#include <RealityCore/Reflection/TypeInfo.h>
#include <RealityEngine/Serialization/PrefabOverrideData.h>
#include <RealityEngine/Serialization/SceneError.h>
#include <RealityEngine/Transform/TransformComponent.h>

#include "Serialization/ExpandedEntity.h"

#include <optional>
#include <span>
#include <string>
#include <vector>

namespace reality::core
{
class TypeRegistry;
}

namespace reality::engine
{

// How the entities of an instance differ from what its prefab gives.
//
// Lifetime: the registry, the vectors and the objects given must outlive it. Threads: the Game Thread.
class OverrideBuilder
{
public:
    // overrides and dependencies: it appends to them. The dependencies are the assets that the overrides name.
    OverrideBuilder(const core::TypeRegistry& types, std::vector<PrefabOverrideData>& overrides,
                    std::vector<core::AssetId>& dependencies) noexcept
        : m_types(types)
        , m_overrides(overrides)
        , m_dependencies(dependencies)
    {
    }

    // The entities must be given in the order of the prefab. unknown: overrides of components that are not registered,
    // of any entity of the instance; those of this one are written again.
    void AddRemovedEntity(SceneEntityId local, std::span<const PrefabOverrideData> unknown);

    // expected: what the prefab gives. transform: the one that it has, or nullptr not to compare it, as in the root.
    // components: those that it has, sorted by the name of their type. Both are not modified.
    SceneError AddEntity(ExpandedEntity& expected, TransformComponent* transform,
                         std::vector<ExpandedComponent>& components,
                         std::span<const PrefabOverrideData> unknown);

private:
    // Sets the properties of a struct that differ, going into those that are structs.
    bool DiffStruct(const core::TypeInfo& type, void* expected, void* actual, const std::string& component,
                    const std::string& prefix, SceneEntityId local, std::vector<PrefabOverrideData>& changes);
    void CollectAssets(const core::TypeInfo& type, void* value);
    void AddUnknown(SceneEntityId local, std::span<const PrefabOverrideData> unknown,
                    std::vector<PrefabOverrideData>& changes);
    // Sorts those of one entity and appends them.
    void Append(std::vector<PrefabOverrideData>& changes);

    const core::TypeRegistry& m_types;
    std::vector<PrefabOverrideData>& m_overrides;
    std::vector<core::AssetId>& m_dependencies;
};

} // namespace reality::engine
