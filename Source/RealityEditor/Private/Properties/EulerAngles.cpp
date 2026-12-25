#include <RealityEditor/Properties/EulerAngles.h>

#include <glm/gtc/quaternion.hpp>

#include <cmath>

namespace reality::editor
{
namespace
{

// Cosine of the pitch below which yaw and roll turn around the same axis.
constexpr double kPole = 1e-7;
constexpr double kSameRotation = 1e-12; // 1 - |dot| of two quaternions.

double Degrees(double radians) noexcept
{
    const double degrees = glm::degrees(radians);
    return degrees <= -180.0 ? degrees + 360.0 : degrees;
}

} // namespace

glm::dquat EulerAngles::ToRotation(const glm::dvec3& degrees) noexcept
{
    const glm::dvec3 radians = glm::radians(degrees);
    return glm::normalize(glm::angleAxis(radians.y, glm::dvec3(0.0, 1.0, 0.0))
                          * glm::angleAxis(radians.x, glm::dvec3(1.0, 0.0, 0.0))
                          * glm::angleAxis(radians.z, glm::dvec3(0.0, 0.0, 1.0)));
}

glm::dvec3 EulerAngles::FromRotation(const glm::dquat& rotation) noexcept
{
    const glm::dmat3 m = glm::mat3_cast(rotation); // m[column][row].
    const double cosine = std::hypot(m[0][1], m[1][1]);
    const double pitch = std::atan2(-m[2][1], cosine);
    if (cosine < kPole)
    {
        return {Degrees(pitch), Degrees(std::atan2(-m[0][2], m[0][0])), 0.0};
    }
    return {Degrees(pitch), Degrees(std::atan2(m[2][0], m[2][2])), Degrees(std::atan2(m[0][1], m[1][1]))};
}

bool EulerAngles::Represents(const glm::dvec3& degrees, const glm::dquat& rotation) noexcept
{
    return 1.0 - std::abs(glm::dot(ToRotation(degrees), rotation)) <= kSameRotation;
}

} // namespace reality::editor
