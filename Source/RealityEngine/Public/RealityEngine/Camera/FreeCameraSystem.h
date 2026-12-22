#pragma once

#include <RealityEngine/Scene/Entity.h>
#include <RealityEngine/Scene/ISystem.h>

#include <string_view>

namespace reality::core
{
class InputSystem;
}

namespace reality::engine
{

// Moves an entity, normally with a camera, as in an editor. For SystemPhase::Update.
//
//              Keyboard and mouse                     First connected gamepad
//   Look       Right button and drag                  Right stick
//   Move       W A S D, along the view                Left stick
//   Down, up   Q, E, along the +Y of the world        Left and right triggers
//   Faster     Left Shift                             Left bumper
//
// The keyboard only moves it while the right button is down, so the keys stay free for the application; meanwhile
// the cursor is captured. The pitch stops at 89 degrees and there is no roll: looking around removes the one that
// the entity had. It uses the time without scale, so it works while the game is paused.
//
// CVars, read in every Update; negative values count as 0:
// - sys.FreeCamera.Speed: meters per second. Defaults to 4.
// - sys.FreeCamera.FastMultiplier: of the speed. Defaults to 5.
// - sys.FreeCamera.MouseSensitivity: degrees per unit of core::InputSystem::GetMouseDelta. Defaults to 0.1.
// - sys.FreeCamera.GamepadLookSpeed: degrees per second. Defaults to 120.
//
// Lifetime: the InputSystem must outlive it.
// Threads: the Game Thread.
class FreeCameraSystem final : public ISystem
{
public:
    explicit FreeCameraSystem(core::InputSystem& input) noexcept;

    // kNullEntity: none. If the entity has no transform, dies or cannot be moved, nothing happens. Without a target
    // the cursor is released.
    void SetTarget(Entity target) noexcept { m_target = target; }
    Entity GetTarget() const noexcept { return m_target; }

    std::string_view GetName() const noexcept override;
    void Update(World& world, const FrameTime& time) override;
    void OnStop(World& world) override; // Releases the cursor.

private:
    void SetCaptured(bool isCaptured);

    core::InputSystem& m_input;
    Entity m_target = kNullEntity;
    bool m_isCaptured = false; // By this system, which only then may release it.
};

} // namespace reality::engine
