#include "Input/GamepadDeadZone.h"

#include <doctest/doctest.h>

#include <glm/geometric.hpp>

#include <limits>

using namespace reality::core;

TEST_CASE("Dead zones are sanitized")
{
    CHECK(GamepadDeadZone::Sanitize(0.2f) == 0.2f);
    CHECK(GamepadDeadZone::Sanitize(-1.0f) == 0.0f);
    CHECK(GamepadDeadZone::Sanitize(2.0f) == 0.95f);
    CHECK(GamepadDeadZone::Sanitize(std::numeric_limits<float>::quiet_NaN()) == 0.0f);
}

TEST_CASE("The dead zone of a stick is radial and rescaled")
{
    CHECK(GamepadDeadZone::ApplyToStick({0.0f, 0.0f}, 0.0f) == glm::vec2(0.0f, 0.0f));
    // Outside on each axis alone, inside as a vector.
    CHECK(GamepadDeadZone::ApplyToStick({0.17f, 0.17f}, 0.25f) == glm::vec2(0.0f, 0.0f));

    const glm::vec2 half = GamepadDeadZone::ApplyToStick({0.0f, -0.625f}, 0.25f);
    CHECK(half.x == 0.0f);
    CHECK(half.y == doctest::Approx(-0.5f));

    const glm::vec2 diagonal = GamepadDeadZone::ApplyToStick({1.0f, 1.0f}, 0.25f);
    CHECK(glm::length(diagonal) == doctest::Approx(1.0f));
    CHECK(diagonal.x == doctest::Approx(diagonal.y));

    const float nan = std::numeric_limits<float>::quiet_NaN();
    CHECK(GamepadDeadZone::ApplyToStick({nan, 0.5f}, 0.25f) == glm::vec2(0.0f, 0.0f));
}

TEST_CASE("The dead zone of a trigger is rescaled")
{
    CHECK(GamepadDeadZone::ApplyToTrigger(0.2f, 0.2f) == 0.0f);
    CHECK(GamepadDeadZone::ApplyToTrigger(0.6f, 0.2f) == doctest::Approx(0.5f));
    CHECK(GamepadDeadZone::ApplyToTrigger(1.0f, 0.2f) == 1.0f);
    CHECK(GamepadDeadZone::ApplyToTrigger(1.5f, 0.2f) == 1.0f);
}
