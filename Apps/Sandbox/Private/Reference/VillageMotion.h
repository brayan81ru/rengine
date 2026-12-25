#pragma once

#include "VillageMover.h"

#include <RealityCore/Math/WorldTransform.h>
#include <RealityEngine/Scene/Entity.h>

#include <vector>

namespace reality::engine
{
class World;
}

namespace reality::sandbox
{

// Moves what moves in the village, which it finds in the World by the tags of VillageCrowd; what is not there stays out.
// Where everything is depends only on the time, and not on the frames that there were before, so that two runs of the
// benchmark draw the same images.
//
// Threads: the Game Thread.
class VillageMotion
{
public:
    // world: the loaded village. Update takes the same one.
    explicit VillageMotion(engine::World& world);

    // time: seconds since the start.
    void Update(engine::World& world, double time) const;

    static core::WorldTransform GetTransform(const VillageMover& mover, double time);

private:
    struct Actor
    {
        engine::Entity entity = engine::kNullEntity;
        VillageMover mover{};
    };

    std::vector<Actor> m_actors;
};

} // namespace reality::sandbox
