#include <RealityCore/Tween/TweenInterpolator.h>

#include <glm/gtc/quaternion.hpp>

namespace reality::core
{

glm::quat TweenInterpolator<glm::quat>::Interpolate(const glm::quat& from, const glm::quat& to,
                                                    double amount) noexcept
{
    return glm::normalize(glm::slerp(from, to, static_cast<float>(amount)));
}

glm::dquat TweenInterpolator<glm::dquat>::Interpolate(const glm::dquat& from, const glm::dquat& to,
                                                      double amount) noexcept
{
    return glm::normalize(glm::slerp(from, to, amount));
}

WorldTransform TweenInterpolator<WorldTransform>::Interpolate(const WorldTransform& from, const WorldTransform& to,
                                                              double amount) noexcept
{
    WorldTransform result;
    result.m_position = TweenInterpolator<glm::dvec3>::Interpolate(from.m_position, to.m_position, amount);
    result.m_rotation = TweenInterpolator<glm::dquat>::Interpolate(from.m_rotation, to.m_rotation, amount);
    result.m_scale = TweenInterpolator<glm::dvec3>::Interpolate(from.m_scale, to.m_scale, amount);
    return result;
}

} // namespace reality::core
