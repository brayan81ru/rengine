#pragma once

#include <RealityEngine/Scene/Entity.h>
#include <RealityEngine/Serialization/SceneContext.h>
#include <RealityEngine/Serialization/SceneError.h>
#include <RealityEngine/Transform/Mobility.h>

#include "Serialization/ExpandedEntity.h"

#include <cstdint>
#include <unordered_map>
#include <vector>

namespace reality::engine
{

class SceneEntityIds;

// Makes the entities of a World from those that SceneExpander gives. Stateless. Threads: the Game Thread.
class SceneCreation
{
public:
    SceneCreation() = delete;

    // Everything that could fail when creating, so that the World is only touched when nothing can.
    // mobilities: by id, of the parents that are outside of entities. parent: the mobility that the parent of the first
    // entity has, if it is not among them. first: the entity of the first one, if it already exists with its id.
    static SceneError Check(const std::vector<ExpandedEntity>& entities, const SceneEntityIds& ids,
                            std::unordered_map<std::uint64_t, Mobility> mobilities, Mobility parent, Entity first);

    // parents: by id, those outside of entities. parent: of the first entity, if it is not one of them. first: the
    // entity of the first one, if it already exists, with its id. roots: replaced with those without parent.
    static void Create(const SceneContext& context, std::vector<ExpandedEntity>& entities,
                       std::unordered_map<std::uint64_t, Entity> parents, Entity parent, Entity first,
                       std::vector<Entity>* roots);
};

} // namespace reality::engine
