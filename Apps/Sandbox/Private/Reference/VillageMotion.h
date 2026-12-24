#pragma once

#include "VillageMover.h"

#include <RealityCore/Math/WorldTransform.h>

#include <vector>

namespace reality::engine
{
class World;
}

namespace reality::sandbox
{

// Moves what moves in the village. Where everything is depends only on the time, and not on the frames that there were
// before, so that two runs of the benchmark draw the same images.
//
// Threads: the Game Thread.
class VillageMotion
{
public:
    explicit VillageMotion(std::vector<VillageMover> movers) noexcept;

    // time: seconds since the start.
    void Update(engine::World& world, double time) const;

    static core::WorldTransform GetTransform(const VillageMover& mover, double time);

private:
    std::vector<VillageMover> m_movers;
};

} // namespace reality::sandbox
