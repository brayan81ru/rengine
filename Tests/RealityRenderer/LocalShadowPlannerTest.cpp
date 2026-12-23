#include "Shadows/LocalShadowPlanner.h"

#include "ForwardPlus/PunctualLightDistance.h"
#include "Shadows/LocalShadowSettings.h"
#include "Shadows/ShadowFilterSettings.h"

#include <RealityRenderer/Scene/PunctualLightProxy.h>
#include <RealityRenderer/Scene/RelativeCamera.h>

#include <doctest/doctest.h>

#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <random>
#include <span>
#include <vector>

using namespace reality::renderer;

namespace
{

constexpr float kFocalPixels = 1260.0f;

struct PlannerFixture
{
    PunctualLightProxy& Add(const glm::dvec3& position, float range = 10.0f)
    {
        PunctualLightProxy& light = lights.emplace_back();
        light.position = position;
        light.range = range;
        light.intensity = 1.0f;
        light.objectId = lights.size();
        return light;
    }

    // Turned around +Y: with 0, towards -Z.
    std::span<const LocalShadowRequest> Update(const glm::dvec3& position, double yaw = 0.0)
    {
        RelativeCamera camera;
        camera.origin = position;
        camera.view = glm::mat4_cast(glm::angleAxis(static_cast<float>(-yaw), glm::vec3(0.0f, 1.0f, 0.0f)));
        camera.projection = glm::mat4(0.0f);
        camera.projection[0][0] = 1.3f;
        camera.projection[1][1] = 2.3f;
        camera.projection[2][3] = -1.0f;
        camera.projection[3][2] = 0.1f;
        camera.viewProjection = camera.projection * camera.view;
        return planner.Update(lights, camera, kFocalPixels, settings, filter, distance);
    }

    const LocalShadowRequest* Find(std::span<const LocalShadowRequest> requests, std::uint32_t light) const
    {
        const auto found = std::ranges::find(requests, light, &LocalShadowRequest::light);
        return found != requests.end() ? &*found : nullptr;
    }

    std::vector<PunctualLightProxy> lights;
    LocalShadowPlanner planner;
    LocalShadowSettings settings;
    ShadowFilterSettings filter;
    PunctualLightDistance distance;
};

} // namespace

TEST_CASE("LocalShadowPlanner: the side comes from the size on the screen, as in the document")
{
    for (const auto& [distance, side] : {std::pair{10.0, 1024u}, {20.0, 1024u}, {40.0, 512u}, {80.0, 256u}})
    {
        PlannerFixture f;
        f.Add({0.0, 0.0, -distance});
        const auto requests = f.Update(glm::dvec3(0.0));
        REQUIRE(requests.size() == 1);
        CHECK(requests[0].side == side);
        CHECK(requests[0].strength == 1.0f);
        CHECK(requests[0].isVisible);
    }
    // What has no shadow.
    PlannerFixture f;
    f.Add({0.0, 0.0, -10.0}).isCastingShadows = false;
    f.Add({0.0, 0.0, -10.0}, 0.0f);
    f.Add({0.0, 0.0, -2000.0});
    CHECK(f.Update(glm::dvec3(0.0)).empty());
}

TEST_CASE("LocalShadowPlanner: a light goes first if what it lights is in the view, wherever it is")
{
    PlannerFixture f;
    f.Add({0.0, 0.0, 5.0}); // Behind the camera, and it reaches 5 m in front of it.
    f.Add({0.0, 0.0, 12.0}); // Behind, and it does not.
    f.Add({0.0, 0.0, -60.0}); // In front, and less important.
    PunctualLightProxy& away = f.Add({0.0, 0.0, 5.0});
    away.type = PunctualLightType::Spot; // Its sphere is in the view, but its cone looks backwards.
    away.direction = {0.0f, 0.0f, 1.0f};
    f.Add({0.0, 0.0, -3.0}).intensity = 0.0f; // Off.
    const auto requests = f.Update(glm::dvec3(0.0));
    REQUIRE(requests.size() == 5);
    CHECK(requests[0].light == 0);
    CHECK(requests[1].light == 2);
    CHECK(requests[1].isVisible);
    for (std::size_t i = 2; i < requests.size(); ++i)
    {
        CHECK_FALSE(requests[i].isVisible);
        CHECK(requests[i].strength == 1.0f);
    }
}

TEST_CASE("LocalShadowPlanner: turning changes neither the side nor the strength of what stays in the view")
{
    // Many more than those that fit with the side that they should have.
    PlannerFixture f;
    std::mt19937 random(3);
    const auto get = [&](double low, double high) { return low + (high - low) * (random() / 4294967296.0); };
    for (int i = 0; i < 60; ++i)
    {
        f.Add({get(-40.0, 40.0), get(0.0, 6.0), get(-40.0, 40.0)}, static_cast<float>(get(4.0, 12.0)));
    }
    std::map<std::uint32_t, LocalShadowRequest> previous;
    std::uint32_t changes = 0;
    std::uint32_t entered = 0;
    std::uint32_t reduced = 0;
    std::uint64_t most = 0;
    for (int i = 0; i <= 720; ++i)
    {
        std::map<std::uint32_t, LocalShadowRequest> current;
        std::uint64_t texels = 0;
        for (const LocalShadowRequest& request : f.Update(glm::dvec3(0.0), glm::radians(1.0 * i)))
        {
            if (!request.isVisible)
            {
                continue;
            }
            current[request.light] = request;
            texels += 6ull * request.side * request.side;
            reduced += request.side < 512 ? 1u : 0u;
            const auto before = previous.find(request.light);
            if (before == previous.end())
            {
                ++entered;
                continue;
            }
            changes += before->second.side != request.side || before->second.strength != request.strength ? 1u : 0u;
        }
        most = std::max(most, texels);
        previous = std::move(current);
    }
    CHECK(changes == 0);
    CHECK(entered > 100);
    CHECK(reduced > 100); // There was not enough room for all of them.
    CHECK(most <= 4096ull * 4096 * 7 / 8);
}

TEST_CASE("LocalShadowPlanner: going back and forth over a limit changes the side once")
{
    PlannerFixture f;
    f.Add(glm::dvec3(0.0));
    std::uint32_t previous = 0;
    std::uint32_t changes = 0;
    for (int i = 0; i < 400; ++i)
    {
        // 25 m is more or less where 1024 begins.
        const auto requests = f.Update({0.0, 0.0, 27.0 + 2.5 * std::sin(0.1 * i)});
        REQUIRE(requests.size() == 1);
        changes += previous != 0 && previous != requests[0].side ? 1u : 0u;
        previous = requests[0].side;
    }
    CHECK(changes <= 1);
    // And far from it, it does change.
    CHECK(f.Update({0.0, 0.0, 15.0})[0].side == 1024);
    CHECK(f.Update({0.0, 0.0, 90.0})[0].side == 256);
}

TEST_CASE("LocalShadowPlanner: with more lights than the limit, the shadows fade before they lose their place")
{
    PlannerFixture f;
    f.settings.maxLights = 16;
    for (int i = 0; i < 200; ++i)
    {
        f.Add({i % 2 == 0 ? 4.0 : -4.0, 3.0, -4.0 * i}, 6.0f + static_cast<float>(i % 7) * 0.3f);
    }
    std::map<std::uint32_t, float> previous;
    float largest = 0.0f;
    std::uint32_t most = 0;
    for (int frame = 0; frame < 1500; ++frame)
    {
        std::map<std::uint32_t, float> current;
        for (const LocalShadowRequest& request : f.Update({0.0, 2.0, 5.0 - 0.1 * frame}))
        {
            if (request.isVisible)
            {
                current[request.light] = request.strength;
            }
        }
        for (const auto& [light, strength] : current)
        {
            // A light that was in the view without a shadow had 0: all of them are in front of the camera.
            const auto before = previous.find(light);
            largest = frame == 0 ? 0.0f
                                 : std::max(largest, std::abs(strength - (before != previous.end() ? before->second : 0.0f)));
        }
        for (const auto& [light, strength] : previous)
        {
            // Those that the camera leaves behind go out of the view with their shadow.
            const bool isBehind = f.lights[light].position.z - f.lights[light].range > 5.0 - 0.1 * frame - 8.0;
            largest = current.contains(light) || isBehind ? largest : std::max(largest, strength);
        }
        most = std::max(most, static_cast<std::uint32_t>(current.size()));
        previous = std::move(current);
    }
    CHECK(largest <= 1.0f / 16.0f + 1.0e-5f);
    CHECK(most >= 10);
    CHECK(most <= 24);
}

TEST_CASE("LocalShadowPlanner: the shadow and the light have their own distance, and fade without a jump")
{
    PlannerFixture f;
    PunctualLightProxy& light = f.Add(glm::dvec3(0.0));
    light.maxShadowDistance = 30.0f;
    light.maxDistance = 40.0f;
    float previous = 1.0f;
    for (int i = 0; i <= 1000; ++i)
    {
        const double distance = 20.0 + 0.015 * i;
        const auto requests = f.Update({0.0, 0.0, distance});
        const float strength = requests.empty() ? 0.0f : requests[0].strength;
        CHECK(strength <= previous);
        CHECK(previous - strength < 0.005f);
        CHECK((distance > 24.0 || strength == 1.0f));
        CHECK((distance < 30.0 || strength == 0.0f));
        previous = strength;
    }
    // The limit of all of them counts too.
    light.maxShadowDistance = 0.0f;
    CHECK(f.Update({0.0, 0.0, 35.0}).size() == 1);
    f.distance.maxShadowDistance = 30.0f;
    CHECK(f.Update({0.0, 0.0, 35.0}).empty());
    f.distance.maxShadowDistance = 0.0f;
    CHECK(f.Update({0.0, 0.0, 41.0}).empty()); // There is no light.
}
