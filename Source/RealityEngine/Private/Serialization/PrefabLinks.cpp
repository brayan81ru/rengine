#include <RealityEngine/Serialization/PrefabLinks.h>

#include <RealityCore/Assert/Assert.h>
#include <RealityEngine/Scene/World.h>
#include <RealityEngine/Serialization/PrefabInstanceComponent.h>
#include <RealityEngine/Serialization/PrefabMemberComponent.h>

#include <vector>

namespace reality::engine
{

Entity PrefabLinks::GetInstance(const World& world, Entity entity)
{
    REALITY_ASSERT(world.IsAlive(entity));
    if (!world.IsAlive(entity))
    {
        return kNullEntity;
    }
    const PrefabMemberComponent* const member = world.GetRegistry().try_get<PrefabMemberComponent>(entity);
    const bool isLinked = member != nullptr && world.IsAlive(member->m_instance)
        && world.GetRegistry().all_of<PrefabInstanceComponent>(member->m_instance);
    return isLinked ? member->m_instance : kNullEntity;
}

void PrefabLinks::Unpack(World& world, Entity instance)
{
    const bool isRoot = world.IsAlive(instance) && world.GetRegistry().all_of<PrefabInstanceComponent>(instance);
    REALITY_ASSERT(isRoot);
    if (!isRoot)
    {
        return;
    }
    Registry& registry = world.GetRegistry();
    std::vector<Entity> members;
    for (const auto [entity, member] : registry.view<PrefabMemberComponent>().each())
    {
        if (member.m_instance == instance)
        {
            members.push_back(entity);
        }
    }
    registry.remove<PrefabMemberComponent>(members.begin(), members.end());
    registry.remove<PrefabInstanceComponent>(instance);
}

} // namespace reality::engine
