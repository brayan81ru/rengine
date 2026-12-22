#include <RealityEngine/Camera/FreeCameraSystem.h>
#include <RealityEngine/Scene/World.h>
#include <RealityEngine/Transform/TransformComponent.h>

#include "FakeInputSource.h"

#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityCore/Input/InputSystem.h>

#include <doctest/doctest.h>

#include <glm/gtc/quaternion.hpp>

#include <cmath>
#include <cstddef>

using namespace reality::core;
using namespace reality::engine;

namespace
{

struct CameraFixture
{
    FakeInputSource source;
    InputSystem input{source};
    World world;
    FreeCameraSystem system{input};
    Entity camera = world.Create();
    FrameTime time;

    CameraFixture()
    {
        REQUIRE(world.GetTransforms().Add(camera) == TransformResult::Success);
        system.SetTarget(camera);
        time.unscaledDelta = 0.5f;
        source.Push({.type = InputEventType::FocusGained});
        input.Update();
    }

    void Press(Key key) { source.Push({.type = InputEventType::KeyPressed, .key = key}); }

    void SetRightButton(bool isDown)
    {
        source.Push({.type = isDown ? InputEventType::MouseButtonPressed : InputEventType::MouseButtonReleased,
                     .mouseButton = MouseButton::Right});
    }

    void MoveMouse(double x, double y)
    {
        m_mouse += glm::dvec2(x, y);
        source.Push({.type = InputEventType::MouseMoved, .vector = m_mouse});
    }

    void Frame()
    {
        input.Update();
        system.Update(world, time);
    }

    WorldTransform Get() const { return world.GetTransforms().GetWorld(camera); }
    glm::dvec3 Forward() const { return Get().m_rotation * glm::dvec3(0.0, 0.0, -1.0); }

    glm::dvec2 m_mouse{0.0, 0.0};
};

void CheckVector(const glm::dvec3& value, const glm::dvec3& expected)
{
    CHECK(value.x == doctest::Approx(expected.x).epsilon(1.0e-6));
    CHECK(value.y == doctest::Approx(expected.y).epsilon(1.0e-6));
    CHECK(value.z == doctest::Approx(expected.z).epsilon(1.0e-6));
}

} // namespace

TEST_CASE("FreeCamera: the keyboard only moves it while the right button is down")
{
    CameraFixture f;
    f.Press(Key::W);
    f.MoveMouse(100.0, 0.0);
    f.Frame();
    CheckVector(f.Get().m_position, glm::dvec3(0.0));
    CheckVector(f.Forward(), glm::dvec3(0.0, 0.0, -1.0));
    CHECK(f.source.GetCursorModeCalls() == 0);

    f.SetRightButton(true);
    f.Frame();
    CheckVector(f.Get().m_position, glm::dvec3(0.0, 0.0, -2.0)); // 4 m/s for half a second, game paused.
    CHECK(f.source.GetCursorMode() == CursorMode::Captured);

    f.Press(Key::LeftShift);
    f.Frame();
    CheckVector(f.Get().m_position, glm::dvec3(0.0, 0.0, -12.0));

    f.SetRightButton(false);
    f.Frame();
    CheckVector(f.Get().m_position, glm::dvec3(0.0, 0.0, -12.0));
    CHECK(f.source.GetCursorMode() == CursorMode::Normal);
    CHECK(f.source.GetCursorModeCalls() == 2);
}

TEST_CASE("FreeCamera: a diagonal is not faster")
{
    CameraFixture f;
    f.SetRightButton(true);
    f.Press(Key::W);
    f.Press(Key::D);
    f.Press(Key::E);
    f.Frame();
    CHECK(glm::length(f.Get().m_position) == doctest::Approx(2.0));
    CHECK(f.Get().m_position.x > 0.0);
    CHECK(f.Get().m_position.y > 0.0);
    CHECK(f.Get().m_position.z < 0.0);
}

TEST_CASE("FreeCamera: looks around without roll and the pitch stops at 89 degrees")
{
    CameraFixture f;
    WorldTransform rolled;
    rolled.m_rotation = glm::angleAxis(0.7, glm::dvec3(0.0, 0.0, 1.0));
    REQUIRE(f.world.GetTransforms().SetLocal(f.camera, rolled) == TransformResult::Success);

    f.SetRightButton(true);
    f.MoveMouse(900.0, 0.0); // 90 degrees to the right.
    f.Frame();
    CheckVector(f.Forward(), glm::dvec3(1.0, 0.0, 0.0));
    CheckVector(f.Get().m_rotation * glm::dvec3(0.0, 1.0, 0.0), glm::dvec3(0.0, 1.0, 0.0));

    for (const double direction : {-1.0, 1.0})
    {
        f.MoveMouse(0.0, direction * 5000.0);
        f.Frame();
        CHECK(glm::degrees(std::asin(f.Forward().y)) == doctest::Approx(-direction * 89.0));
        // Still the same heading, and upright.
        CHECK(f.Forward().x > 0.0);
        CHECK((f.Get().m_rotation * glm::dvec3(0.0, 1.0, 0.0)).y > 0.0);
    }
}

TEST_CASE("FreeCamera: the first connected gamepad")
{
    CameraFixture f;
    GamepadState state;
    state.axes[static_cast<std::size_t>(GamepadAxis::LeftY)] = 1.0f;
    f.source.Connect(3, "Pad", state);
    f.Frame();
    CheckVector(f.Get().m_position, glm::dvec3(0.0, 0.0, -2.0));
    CHECK(f.source.GetCursorModeCalls() == 0);

    f.source.GetState(3).axes[static_cast<std::size_t>(GamepadAxis::LeftY)] = 0.0f;
    f.source.GetState(3).axes[static_cast<std::size_t>(GamepadAxis::RightX)] = 1.0f;
    f.Frame(); // 120 degrees per second.
    CHECK(glm::degrees(std::atan2(-f.Forward().x, -f.Forward().z)) == doctest::Approx(-60.0));
}

TEST_CASE("FreeCamera: negative speeds are 0")
{
    CameraFixture f;
    CVarRegistry::Get().Set("sys.FreeCamera.Speed", CVarValue{-3.0f}, CVarLayer::Runtime);
    f.SetRightButton(true);
    f.Press(Key::W);
    f.Frame();
    CVarRegistry::Get().Clear("sys.FreeCamera.Speed", CVarLayer::Runtime);
    CheckVector(f.Get().m_position, glm::dvec3(0.0));
}

TEST_CASE("FreeCamera: releases the cursor without a target it can move, and when it stops")
{
    CameraFixture f;
    f.SetRightButton(true);
    f.Frame();
    CHECK(f.source.GetCursorMode() == CursorMode::Captured);

    SUBCASE("no target")
    {
        f.system.SetTarget(kNullEntity);
        f.Frame();
    }
    SUBCASE("destroyed")
    {
        f.world.Destroy(f.camera);
        f.Frame();
    }
    SUBCASE("mobility locked")
    {
        REQUIRE(f.world.GetTransforms().SetMobility(f.camera, Mobility::Static) == TransformResult::Success);
        f.world.GetTransforms().SetMobilityLocked(true);
        f.Press(Key::W);
        f.Frame();
        CheckVector(f.Get().m_position, glm::dvec3(0.0));
    }
    SUBCASE("stop")
    {
        f.system.OnStop(f.world);
    }
    CHECK(f.source.GetCursorMode() == CursorMode::Normal);
}

TEST_CASE("FreeCamera: does not release a cursor that someone else captured")
{
    CameraFixture f;
    f.input.SetCursorMode(CursorMode::Captured);
    f.SetRightButton(true);
    f.Frame();
    f.SetRightButton(false);
    f.Frame();
    f.system.OnStop(f.world);
    CHECK(f.source.GetCursorMode() == CursorMode::Captured);
}
