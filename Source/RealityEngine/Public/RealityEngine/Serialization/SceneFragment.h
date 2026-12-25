#pragma once

#include <RealityEngine/Serialization/FragmentPlace.h>
#include <RealityEngine/Serialization/FragmentPrefabLink.h>
#include <RealityEngine/Serialization/SceneData.h>

#include <cstddef>
#include <vector>

namespace reality::engine
{

// Some entities of a World with their descendants, to bring them back exactly, or as a copy. For the undo and to duplicate;
// it is never a file. See SceneFragments.
//
// Unlike a scene, the entities of the instances of prefabs are written whole, as ordinary ones, with their links apart. So a
// single member can be captured, and restoring does not need the prefab nor depends on its changes.
//
// Ownership: whoever keeps it. A value type.
struct SceneFragment
{
    SceneData m_data; // With the rules of a scene, and without m_instances nor m_dependencies. Unknown components included.
    std::vector<FragmentPlace> m_places; // One for each root, in the order of m_data.
    std::vector<FragmentPrefabLink> m_links; // In the order of m_data.

    bool IsEmpty() const noexcept { return m_data.m_entities.empty(); }

    // An estimate of its memory, for the limit of the undo.
    std::size_t GetByteSize() const noexcept;
};

} // namespace reality::engine
