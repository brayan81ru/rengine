#pragma once

#include <RealityCore/Formats/AssetId.h>
#include <RealityEngine/Serialization/SceneError.h>

#include "Serialization/ExpandedEntity.h"

#include <cstddef>
#include <set>
#include <string>
#include <vector>

namespace reality::core
{
class TypeRegistry;
}

namespace reality::engine
{

class ComponentRegistry;
class PrefabLibrary;
struct PrefabOverrideData;
struct SceneData;

// Turns a SceneData into the entities that it means: reads the components, expands the instances of prefabs as
// SceneData explains and applies their overrides. It touches no World, so a file that cannot be loaded changes nothing.
//
// What is no longer in a prefab is skipped with a warning, once for each thing and object. What the program does not
// know is kept, see UnknownDataComponent, also with a warning.
//
// CVars, which bound what a file can ask for:
// - sys.Scene.MaxEntities: of a scene once expanded. Defaults to 1000000.
// - sys.Scene.MaxPrefabDepth: of prefabs inside of prefabs. Defaults to 64.
//
// Lifetime: the registries and the library must outlive it. Cheap to create, one for each operation.
// Threads: the Game Thread.
class SceneExpander
{
public:
    SceneExpander(const core::TypeRegistry& types, const ComponentRegistry& components,
                  const PrefabLibrary& prefabs) noexcept
        : m_types(types)
        , m_components(components)
        , m_prefabs(prefabs)
    {
    }

    // data: valid, see SceneDataValidator. isPrefab: decides where an entity whose parent is gone ends up: under the
    // root of the prefab, or without parent. entities: replaced; not usable after a failure.
    SceneError Expand(const SceneData& data, bool isPrefab, std::vector<ExpandedEntity>& entities);

    // One instance, with the transform that the prefab has. It is added to entities, the root first.
    SceneError ExpandInstance(core::AssetId prefab, SceneEntityId instance,
                              const std::vector<PrefabOverrideData>& overrides, std::vector<ExpandedEntity>& entities);

private:
    // unknown: those of the types that are not registered. Both have one element for each entity of data.
    SceneError ReadComponents(const SceneData& data, std::vector<std::vector<ExpandedComponent>>& components,
                              std::vector<std::vector<UnknownComponentData>>& unknown);
    SceneError ApplyOverrides(const std::vector<PrefabOverrideData>& overrides,
                              std::vector<ExpandedEntity>& entities);
    SceneError ApplyOverride(const PrefabOverrideData& change, ExpandedEntity& entity);
    void Warn(const std::string& message);

    const core::TypeRegistry& m_types;
    const ComponentRegistry& m_components;
    const PrefabLibrary& m_prefabs;
    std::set<std::string> m_warnings; // Already logged.
    std::size_t m_depth = 0;
    std::size_t m_total = 0;
};

} // namespace reality::engine
