#include <RealityEngine/Scene/World.h>

#include <RealityCore/Assert/Assert.h>
#include <RealityEngine/Transform/TransformComponent.h>

#include <cstddef>

namespace reality::engine
{

World::World()
    : m_transforms(m_registry)
{
}

World::~World() = default;

Entity World::Create()
{
    return m_registry.create();
}

void World::Destroy(Entity entity)
{
    REALITY_ASSERT(IsAlive(entity));
    if (!IsAlive(entity))
    {
        return;
    }
    if (m_registry.all_of<TransformComponent>(entity))
    {
        m_transforms.DestroyTree(entity);
    }
    else
    {
        m_registry.destroy(entity);
    }
}

void World::DestroyLater(Entity entity)
{
    m_destroyLater.push_back(entity);
}

void World::FlushDestroyed()
{
    // By index: destroying may ask for more, through the signals of the registry.
    for (std::size_t index = 0; index < m_destroyLater.size(); ++index)
    {
        const Entity entity = m_destroyLater[index];
        if (IsAlive(entity))
        {
            Destroy(entity);
        }
    }
    m_destroyLater.clear();
}

} // namespace reality::engine
