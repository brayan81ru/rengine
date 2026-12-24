#pragma once

#include <RealityCore/Math/Glm.h>
#include <RealityEngine/Scene/Entity.h>

namespace reality::sandbox
{

// Something of the village that moves, with what VillageMotion needs to know where it is at any time.
struct VillageMover
{
    engine::Entity entity = engine::kNullEntity;
    // From one end of a straight way to the other and back, looking ahead. Equal: it stays there and turns around Z.
    glm::dvec3 start{0.0};
    glm::dvec3 end{0.0};
    glm::dvec3 offset{0.0}; // From who walks to what it carries, in its axes. Added to the way.
    double speed = 1.0; // Meters per second, or radians per second.
    double phase = 0.0; // Meters or radians, at the time 0.
};

} // namespace reality::sandbox
