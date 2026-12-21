#pragma once

#include <RealityCore/Math/Aabb.h>
#include <RealityCore/Math/Glm.h>
#include <RealityCore/Math/WorldTransform.h>

namespace reality::core
{

// Reference point, usually the camera, for the conversion of world space to float.
// The only place of the engine that narrows world coordinates: it subtracts in double and then
// rounds, so the error depends on the distance to the origin, not to the center of the world.
//
// Values relative to different origins must not be mixed: keep the origin next to them, also the
// one of the previous frame for motion vectors.
//
// A value type: no ownership; immutable, so it may be read from any thread.
class WorldOrigin
{
public:
    explicit WorldOrigin(const glm::dvec3& position) noexcept
        : m_position(position)
    {
    }

    const glm::dvec3& GetPosition() const noexcept { return m_position; }

    glm::vec3 ToRelative(const glm::dvec3& worldPosition) const noexcept;

    // Rounds outwards, so the result always contains the exact box. Empty in, empty out.
    Aabb ToRelative(const WorldAabb& worldBounds) const noexcept;

    // Matrix from local space to origin-relative space.
    glm::mat4 ToRelativeMatrix(const WorldTransform& transform) const noexcept;

    glm::dvec3 ToWorld(const glm::vec3& relativePosition) const noexcept;

private:
    glm::dvec3 m_position;
};

} // namespace reality::core
