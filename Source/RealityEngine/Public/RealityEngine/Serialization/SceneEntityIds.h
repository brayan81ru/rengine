#pragma once

#include <RealityEngine/Scene/Entity.h>
#include <RealityEngine/Serialization/SceneEntityId.h>

#include <cstdint>
#include <random>
#include <unordered_map>

namespace reality::engine
{

class World;

// Gives the entities of a World their SceneEntityId, and finds them by it. The only one that writes SceneIdComponent.
//
// Destroyed entities need no notice: their ids stop being found, and may be used again.
//
// Ownership: whoever owns the World, one for each. Lifetime: the World must outlive it. Threads: see World.
class SceneEntityIds
{
public:
    // The new ids are random, so that two people who edit the same scene do not create the same ones.
    explicit SceneEntityIds(World& world);

    // With a fixed seed, for tests and for scenes made by code, which must be the same in every run.
    SceneEntityIds(World& world, std::uint64_t seed);

    SceneEntityIds(const SceneEntityIds&) = delete;
    SceneEntityIds& operator=(const SceneEntityIds&) = delete;

    // The one that it has, or a new one that no other entity has. entity: alive (asserted).
    SceneEntityId GetOrCreate(Entity entity);

    // Zero if it has none. entity: alive (asserted).
    SceneEntityId Get(Entity entity) const;

    // For SceneLoader. false, and nothing changes, if another entity that is alive has it. id: not zero, and entity:
    // alive and without id (asserted).
    bool Assign(Entity entity, SceneEntityId id);

    // kNullEntity if no entity has it. Constant time.
    Entity Find(SceneEntityId id) const;

private:
    World& m_world;
    std::unordered_map<std::uint64_t, Entity> m_entities; // May have dead ones: every search checks the entity.
    std::mt19937_64 m_random;
};

} // namespace reality::engine
