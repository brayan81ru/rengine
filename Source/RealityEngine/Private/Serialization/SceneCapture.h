#pragma once

#include <RealityEngine/Scene/Entity.h>
#include <RealityEngine/Serialization/SceneContext.h>
#include <RealityEngine/Serialization/SceneData.h>
#include <RealityEngine/Serialization/SceneError.h>

#include "Serialization/ExpandedEntity.h"

#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace reality::engine
{

// One saving of the entities of a World, see SceneSaver.
//
// Lifetime: one call to Run. Threads: the Game Thread.
class SceneCapture
{
public:
    explicit SceneCapture(const SceneContext& context) noexcept
        : m_context(context)
    {
    }

    // root: the entity to save as a prefab, or kNullEntity for every entity as a scene. data: empty.
    SceneError Run(Entity root, SceneData& data);

private:
    struct Instance
    {
        std::vector<ExpandedEntity> expected; // What its prefab gives.
        std::vector<Entity> actual; // For each one, or kNullEntity if it is gone.
    };

    // Which entity of which instance a member is.
    struct Member
    {
        Entity instance = kNullEntity;
        std::size_t index = 0;
    };

    void Gather(Entity root);
    SceneError FindInstances();
    SceneError CheckStructure(const Instance& instance, Entity root) const;
    SceneError CopyComponents(bool isPrefab);
    SceneError Emit(Entity entity, SceneData& data);
    bool IsMember(Entity entity) const; // Of an instance, other than its root.
    Entity GetParent(Entity entity) const;

    SceneContext m_context;
    std::vector<Entity> m_entities; // Those that are saved.
    std::unordered_set<Entity> m_saved;
    std::unordered_map<Entity, Instance> m_instances; // By their root.
    std::unordered_map<Entity, Member> m_members;
    std::unordered_map<Entity, std::vector<ExpandedComponent>> m_components;
    std::vector<Entity> m_emitted; // In the order of SceneData::m_entities.
};

} // namespace reality::engine
