#include <RealityEngine/Serialization/SceneEntityIds.h>

#include <RealityCore/Assert/Assert.h>
#include <RealityEngine/Scene/World.h>
#include <RealityEngine/Serialization/SceneIdComponent.h>

namespace reality::engine
{

namespace
{

std::uint64_t MakeSeed()
{
    std::random_device device;
    return (std::uint64_t{device()} << 32) ^ std::uint64_t{device()};
}

} // namespace

SceneEntityIds::SceneEntityIds(World& world)
    : SceneEntityIds(world, MakeSeed())
{
}

SceneEntityIds::SceneEntityIds(World& world, std::uint64_t seed)
    : m_world(world)
    , m_random(seed)
{
}

SceneEntityId SceneEntityIds::GetOrCreate(Entity entity)
{
    if (const SceneEntityId existing = Get(entity); existing.m_value != 0 || !m_world.IsAlive(entity))
    {
        return existing;
    }
    SceneEntityId id;
    do
    {
        id.m_value = m_random();
    } while (id.m_value == 0 || Find(id) != kNullEntity);
    Assign(entity, id);
    return id;
}

SceneEntityId SceneEntityIds::Get(Entity entity) const
{
    REALITY_ASSERT(m_world.IsAlive(entity));
    if (!m_world.IsAlive(entity))
    {
        return {};
    }
    const SceneIdComponent* const component = m_world.GetRegistry().try_get<SceneIdComponent>(entity);
    return component != nullptr ? component->Get() : SceneEntityId{};
}

bool SceneEntityIds::Assign(Entity entity, SceneEntityId id)
{
    const bool isValid =
        id.m_value != 0 && m_world.IsAlive(entity) && !m_world.GetRegistry().all_of<SceneIdComponent>(entity);
    REALITY_ASSERT(isValid);
    if (!isValid || Find(id) != kNullEntity)
    {
        return false;
    }
    m_world.GetRegistry().emplace<SceneIdComponent>(entity, SceneIdComponent(id));
    m_entities.insert_or_assign(id.m_value, entity);
    return true;
}

Entity SceneEntityIds::Find(SceneEntityId id) const
{
    const auto found = m_entities.find(id.m_value);
    return found != m_entities.end() && m_world.IsAlive(found->second) ? found->second : kNullEntity;
}

} // namespace reality::engine
