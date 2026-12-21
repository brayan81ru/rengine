#include <RealityCore/Math/WorldOrigin.h>

#include <glm/gtc/quaternion.hpp>

#include <cmath>
#include <limits>

namespace reality::core
{

namespace
{

// Largest float not greater than the exact value of a - b.
float SubtractRoundingDown(double a, double b) noexcept
{
    double difference = a - b;

    // Knuth's TwoSum: the exact rounding error of the double subtraction.
    const double bVirtual = a - difference;
    const double error = (a - (difference + bVirtual)) + (bVirtual - b);
    if (error < 0.0)
    {
        difference = std::nextafter(difference, -std::numeric_limits<double>::infinity());
    }

    float result = static_cast<float>(difference);
    if (static_cast<double>(result) > difference)
    {
        result = std::nextafter(result, -std::numeric_limits<float>::infinity());
    }
    return result;
}

// Smallest float not less than the exact value of a - b.
float SubtractRoundingUp(double a, double b) noexcept
{
    return -SubtractRoundingDown(-a, -b);
}

} // namespace

glm::vec3 WorldOrigin::ToRelative(const glm::dvec3& worldPosition) const noexcept
{
    return glm::vec3(worldPosition - m_position);
}

Aabb WorldOrigin::ToRelative(const WorldAabb& worldBounds) const noexcept
{
    if (worldBounds.IsEmpty())
    {
        return Aabb();
    }

    const glm::dvec3& min = worldBounds.GetMin();
    const glm::dvec3& max = worldBounds.GetMax();
    return Aabb(glm::vec3(SubtractRoundingDown(min.x, m_position.x),
                          SubtractRoundingDown(min.y, m_position.y),
                          SubtractRoundingDown(min.z, m_position.z)),
                glm::vec3(SubtractRoundingUp(max.x, m_position.x),
                          SubtractRoundingUp(max.y, m_position.y),
                          SubtractRoundingUp(max.z, m_position.z)));
}

glm::mat4 WorldOrigin::ToRelativeMatrix(const WorldTransform& transform) const noexcept
{
    const glm::dmat3 rotation = glm::mat3_cast(transform.m_rotation);
    return glm::mat4(glm::vec4(glm::vec3(rotation[0] * transform.m_scale.x), 0.0f),
                     glm::vec4(glm::vec3(rotation[1] * transform.m_scale.y), 0.0f),
                     glm::vec4(glm::vec3(rotation[2] * transform.m_scale.z), 0.0f),
                     glm::vec4(ToRelative(transform.m_position), 1.0f));
}

glm::dvec3 WorldOrigin::ToWorld(const glm::vec3& relativePosition) const noexcept
{
    return m_position + glm::dvec3(relativePosition);
}

} // namespace reality::core
