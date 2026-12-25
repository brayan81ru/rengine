#pragma once

#include <RealityEngine/Serialization/PrefabOverrideData.h>
#include <RealityEngine/Serialization/UnknownComponentData.h>

#include <vector>

namespace reality::engine
{

// What the file of an entity had and this program does not understand, such as the components of a plugin that is not
// installed. SceneLoader keeps it here and SceneSaver writes it back with the same bytes, so that opening and saving a
// scene loses nothing. The EntityReferences inside are corrected as the others, by core::ArchiveElements.
//
// If the type is registered again, the next load makes it an ordinary component.
//
// Not reflected. Written only by SceneLoader and SceneFragments; a tool may remove it, if the user asks. Threads: see World.
struct UnknownDataComponent
{
    std::vector<UnknownComponentData> m_components; // By type, strictly increasing in byte order.

    // Only in the root of an instance: the overrides of components that are not registered. Those of a prefab are not here:
    // the prefab still has them.
    std::vector<PrefabOverrideData> m_overrides;
};

} // namespace reality::engine
