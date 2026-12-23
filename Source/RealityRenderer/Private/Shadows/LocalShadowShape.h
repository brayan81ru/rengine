#pragma once

#include <RealityCore/Math/Glm.h>

#include <cstdint>

namespace reality::renderer
{

// What a point or spot light sees, without its resolution: if two are equal, so are their maps. LocalShadowLayout::MakeShape
// makes it. In double and in world space, so it does not depend on the camera.
struct LocalShadowShape
{
    static constexpr std::uint32_t kMaxFaces = 6;

    glm::dvec3 position{0.0};

    // Orthonormal: right x up = -forward. A point light has the axes of the world, so turning its entity changes nothing.
    glm::dvec3 right{1.0, 0.0, 0.0};
    glm::dvec3 up{0.0, 1.0, 0.0};
    glm::dvec3 forward{0.0, 0.0, -1.0}; // Where a spot looks.

    // 1: a spot. 5: a spot that is too wide for a plane, which sees with all the faces of a cube but the one behind it.
    // 6: a point light. The faces look at forward, right, -right, up, -up and -forward, in this order.
    std::uint32_t faceCount = kMaxFaces;
    float tanHalfAngle = 1.0f; // Of what a face has to see. 1 with a cube.

    float nearPlane = 0.01f; // Meters, along the axis of each face. At least the radius of the source.
    float range = 10.0f; // Meters, greater than nearPlane: the far plane.

    bool operator==(const LocalShadowShape&) const = default;
};

} // namespace reality::renderer
