#include "VillageMotion.h"

#include "VillageCrowd.h"

#include <RealityEngine/Scene/World.h>
#include <RealityEngine/Transform/TagComponent.h>

#include <glm/gtc/quaternion.hpp>

#include <cmath>

namespace reality::sandbox
{

VillageMotion::VillageMotion(engine::World& world)
{
    for (const VillageMover& mover : VillageCrowd::GetMovers())
    {
        const engine::Tag tag = engine::Tag::FromName(mover.tag);
        for (const auto [entity, tags] : world.GetRegistry().view<engine::TagComponent>().each())
        {
            if (tags.Has(tag))
            {
                m_actors.push_back({entity, mover});
                break;
            }
        }
    }
}

core::WorldTransform VillageMotion::GetTransform(const VillageMover& mover, double time)
{
    core::WorldTransform transform;
    const double travelled = mover.phase + mover.speed * time;
    const glm::dvec3 way = mover.end - mover.start;
    const double length = glm::length(way);
    if (length <= 0.0)
    {
        transform.m_position = mover.start + mover.offset;
        transform.m_rotation = glm::angleAxis(travelled, glm::dvec3(0.0, 0.0, 1.0));
        return transform;
    }
    const double lap = travelled - 2.0 * length * std::floor(travelled / (2.0 * length));
    const bool isReturning = lap > length;
    const glm::dvec3 forward = way / (isReturning ? -length : length);
    // The meshes look at +Z.
    transform.m_rotation = glm::angleAxis(std::atan2(forward.x, forward.z), glm::dvec3(0.0, 1.0, 0.0));
    transform.m_position = mover.start + way * ((isReturning ? 2.0 * length - lap : lap) / length)
        + transform.m_rotation * mover.offset;
    return transform;
}

void VillageMotion::Update(engine::World& world, double time) const
{
    for (const Actor& actor : m_actors)
    {
        // It only fails under a parent or if it is Static, as an edited scene may have it: then it stays.
        static_cast<void>(world.GetTransforms().SetLocal(actor.entity, GetTransform(actor.mover, time)));
    }
}

} // namespace reality::sandbox
