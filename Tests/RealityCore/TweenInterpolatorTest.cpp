#include <RealityCore/Tween/TweenInterpolator.h>

#include <glm/gtc/quaternion.hpp>

#include <doctest/doctest.h>

#include <cmath>

using namespace reality::core;

TEST_CASE("TweenInterpolator: numbers and vectors, also beyond the ends")
{
    CHECK(TweenInterpolator<float>::Interpolate(2.0f, 4.0f, 0.5) == 3.0f);
    CHECK(TweenInterpolator<double>::Interpolate(2.0, 4.0, 1.5) == 5.0);
    CHECK(TweenInterpolator<glm::vec3>::Interpolate(glm::vec3(0.0f), glm::vec3(4.0f), -0.25) == glm::vec3(-1.0f));
}

TEST_CASE("TweenInterpolator: rotations take the shortest path")
{
    const glm::dquat start = glm::angleAxis(0.0, glm::dvec3(0.0, 1.0, 0.0));
    const glm::dquat end = -glm::angleAxis(1.0, glm::dvec3(0.0, 1.0, 0.0));
    const glm::dquat middle = TweenInterpolator<glm::dquat>::Interpolate(start, end, 0.5);
    CHECK(std::abs(glm::dot(middle, glm::angleAxis(0.5, glm::dvec3(0.0, 1.0, 0.0)))) == doctest::Approx(1.0));
    CHECK(glm::length(middle) == doctest::Approx(1.0));

    const glm::quat single = TweenInterpolator<glm::quat>::Interpolate(glm::quat(start), glm::quat(end), 1.4);
    CHECK(glm::length(single) == doctest::Approx(1.0f));
}

TEST_CASE("TweenInterpolator: a transform part by part")
{
    WorldTransform from;
    WorldTransform to;
    to.m_position = glm::dvec3(10.0, 0.0, 0.0);
    to.m_rotation = glm::angleAxis(2.0, glm::dvec3(0.0, 0.0, 1.0));
    to.m_scale = glm::dvec3(3.0);
    const WorldTransform middle = TweenInterpolator<WorldTransform>::Interpolate(from, to, 0.5);
    CHECK(middle.m_position == glm::dvec3(5.0, 0.0, 0.0));
    CHECK(middle.m_scale == glm::dvec3(2.0));
    CHECK(std::abs(glm::dot(middle.m_rotation, glm::angleAxis(1.0, glm::dvec3(0.0, 0.0, 1.0))))
          == doctest::Approx(1.0));
}
