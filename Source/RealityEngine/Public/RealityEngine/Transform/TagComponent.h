#pragma once

#include <RealityEngine/Transform/Tag.h>

#include <span>
#include <vector>

namespace reality::core
{
class TypeRegistry;
}

namespace reality::engine
{

// The tags of an entity, as many as wanted. Only the entities with tags have it. Children do not inherit them.
//
// Threads: see World.
class TagComponent
{
public:
    // false if it already had it.
    bool Add(Tag tag);

    // false if it did not have it.
    bool Remove(Tag tag);

    bool Has(Tag tag) const noexcept;

    // Sorted by value and without repetitions.
    std::span<const Tag> GetTags() const noexcept { return m_tags; }

    // Used by EngineTypes, after Tag.
    static void RegisterType(core::TypeRegistry& registry);

private:
    std::vector<Tag> m_tags;
};

} // namespace reality::engine
