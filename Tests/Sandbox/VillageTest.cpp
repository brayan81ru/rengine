// The reference scene of the benchmark: two runs have to see the same.
#include "Reference/VillageMotion.h"
#include "Reference/VillageRoute.h"

#include <doctest/doctest.h>

#include <glm/glm.hpp>

using namespace reality;
using sandbox::VillageMotion;
using sandbox::VillageRoute;

TEST_CASE("Village: the way of the camera is continuous, over the ground, and the same every time")
{
    constexpr int kSteps = 2880;
    core::WorldTransform previous = VillageRoute::GetPose(0.0);
    double longest = 0.0;
    double lowest = previous.m_position.y;
    double turn = 1.0;
    for (int i = 1; i <= kSteps; ++i)
    {
        const double progress = static_cast<double>(i) / kSteps;
        const core::WorldTransform pose = VillageRoute::GetPose(progress);
        CHECK(pose.m_position == VillageRoute::GetPose(progress).m_position);
        longest = glm::max(longest, glm::length(pose.m_position - previous.m_position));
        turn = glm::min(turn, glm::abs(glm::dot(pose.m_rotation, previous.m_rotation)));
        lowest = glm::min(lowest, pose.m_position.y);
        previous = pose;
    }
    CHECK(longest < 0.5); // At 120 frames per second.
    CHECK(turn > 0.999);
    CHECK(lowest > 1.0);
    CHECK(VillageRoute::GetPose(2.0).m_position == VillageRoute::GetPose(1.0).m_position);
}

TEST_CASE("Village: who walks goes from an end to the other and back, whatever the frames there were before")
{
    sandbox::VillageMover walker;
    walker.start = {0.0, 0.0, 0.0};
    walker.end = {0.0, 0.0, 10.0};
    walker.speed = 2.0;
    walker.phase = 1.0;
    CHECK(VillageMotion::GetTransform(walker, 0.0).m_position.z == doctest::Approx(1.0));
    CHECK(VillageMotion::GetTransform(walker, 2.0).m_position.z == doctest::Approx(5.0));
    CHECK(VillageMotion::GetTransform(walker, 7.0).m_position.z == doctest::Approx(5.0)); // On the way back.
    CHECK(VillageMotion::GetTransform(walker, 10.0).m_position.z == doctest::Approx(1.0));
}
