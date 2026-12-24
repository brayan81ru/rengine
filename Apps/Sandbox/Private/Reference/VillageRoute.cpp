#include "VillageRoute.h"

#include <RealityCore/Math/Glm.h>

#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <cstddef>
#include <iterator>

namespace reality::sandbox
{

namespace
{

struct Key
{
    glm::dvec3 position;
    glm::dvec2 angles; // Yaw, to the left, and pitch. Degrees.
};

// The same time from each one to the next one.
constexpr Key kKeys[] = {
    {{1.2, 1.7, 23.0}, {0.0, -3.0}},
    {{0.5, 1.7, 1.0}, {6.0, -2.0}},
    {{-1.0, 1.7, -21.0}, {-28.0, 0.0}},
    {{0.0, 1.7, -43.0}, {8.0, -2.0}},
    {{0.0, 1.8, -58.0}, {-85.0, -2.0}},
    {{8.0, 3.5, -60.0}, {-150.0, -5.0}},
    {{16.0, 13.0, -54.0}, {-205.0, -16.0}},
    {{20.0, 21.0, -92.0}, {-196.0, -20.0}},
    {{36.0, 4.0, -122.0}, {-175.0, -4.0}},
    {{38.0, 1.7, -106.0}, {-215.0, -1.0}},
};

// Source: Catmull and Rom, "A Class of Local Interpolating Splines", 1974.
template <typename Vector>
Vector Interpolate(const Vector& before, const Vector& from, const Vector& to, const Vector& after, double t)
{
    return 0.5
        * (2.0 * from + (to - before) * t + (2.0 * before - 5.0 * from + 4.0 * to - after) * (t * t)
           + (3.0 * from - before - 3.0 * to + after) * (t * t * t));
}

} // namespace

core::WorldTransform VillageRoute::GetPose(double progress)
{
    constexpr std::size_t kLast = std::size(kKeys) - 1;
    const double place = std::clamp(progress, 0.0, 1.0) * static_cast<double>(kLast);
    const std::size_t segment = std::min(static_cast<std::size_t>(place), kLast - 1);
    const double t = place - static_cast<double>(segment);
    const Key& before = kKeys[segment == 0 ? 0 : segment - 1];
    const Key& from = kKeys[segment];
    const Key& to = kKeys[segment + 1];
    const Key& after = kKeys[std::min(segment + 2, kLast)];

    core::WorldTransform pose;
    pose.m_position = Interpolate(before.position, from.position, to.position, after.position, t);
    const glm::dvec2 angles =
        glm::radians(Interpolate(before.angles, from.angles, to.angles, after.angles, t));
    pose.m_rotation = glm::angleAxis(angles.x, glm::dvec3(0.0, 1.0, 0.0))
        * glm::angleAxis(angles.y, glm::dvec3(1.0, 0.0, 0.0));
    return pose;
}

} // namespace reality::sandbox
