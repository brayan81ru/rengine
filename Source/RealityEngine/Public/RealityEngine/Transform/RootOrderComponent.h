#pragma once

#include <cstdint>

namespace reality::engine
{

// The place of an entity without parent among the others, which HierarchyComponent cannot link. Ignored while it has a
// parent. Without it, the entity goes after those that have it, by SceneEntityId.
//
// Not reflected: in a file, the order is the one of SceneData::m_entities. Written only by SiblingOrder and SceneLoader.
// Threads: see World.
struct RootOrderComponent
{
    std::uint64_t m_order = 0; // Only its comparison means something.
};

} // namespace reality::engine
