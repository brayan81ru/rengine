#pragma once

#include "VillageMover.h"

#include <vector>

namespace reality::sandbox
{

// Everything that moves in the village: the sails of the windmill, the people who walk and the lanterns of the first of
// them. It is code and not data of the scene: Scenes/Village.rscene only says which entity is each one, by its tag.
class VillageCrowd
{
public:
    VillageCrowd() = delete;

    // The sails first, and then each villager, followed by its lantern if it has one.
    static std::vector<VillageMover> GetMovers();
};

} // namespace reality::sandbox
