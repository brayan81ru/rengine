#pragma once

#include <RealityCore/Formats/AssetId.h>
#include <RealityEngine/Serialization/ComponentTableData.h>
#include <RealityEngine/Serialization/PrefabInstanceData.h>
#include <RealityEngine/Serialization/SceneEntityData.h>

#include <vector>

namespace reality::engine
{

// The content of a .rscene or a .rprefab: the object that its archive stores. Flat, so that the depth of the hierarchy
// has no limit. SceneSaver makes it from a World, SceneLoader does the opposite, and SceneSerializer turns it into a file.
//
// A prefab is the same, with one more rule: the first entity has a transform and no parent, and all the others with a
// transform are its descendants. It may be an instance of another prefab, which makes it a variant.
//
// Prefabs may contain instances of others, without cycles. To expand one: load the inner ones first; each of their
// entities takes the id Derive(instance, local), except the root, which takes the one of the instance; the references
// among them change in the same way; and then the overrides are applied.
struct SceneData
{
    // Parents before children, and siblings in their order. An entity that was added to an instance comes after it, and
    // is a sibling after those of the prefab. Without repeated ids.
    std::vector<SceneEntityData> m_entities;
    std::vector<ComponentTableData> m_components; // By type, strictly increasing in byte order.
    std::vector<PrefabInstanceData> m_instances; // In the order of m_entities, each one used exactly once.

    // Not in the archive: SceneSaver fills it and SceneSerializer::Write stores it in SceneSection::Dependencies, with
    // its rules. Empty after a Read.
    std::vector<core::AssetId> m_dependencies;
};

} // namespace reality::engine
