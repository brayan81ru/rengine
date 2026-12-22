#include <RealityEngine/Camera/FreeCameraSystem.h>

#include <RealityCore/CVar/CVar.h>
#include <RealityCore/Input/InputSystem.h>
#include <RealityEngine/Scene/World.h>
#include <RealityEngine/Transform/TransformComponent.h>

#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace reality::engine
{
namespace
{

core::CVar<float> CVarSpeed("sys.FreeCamera.Speed", 4.0f, "Speed of the free camera, in meters per second.");
core::CVar<float> CVarFastMultiplier("sys.FreeCamera.FastMultiplier", 5.0f,
                                     "Multiplier of the speed of the free camera while going faster.");
core::CVar<float> CVarMouseSensitivity("sys.FreeCamera.MouseSensitivity", 0.1f,
                                       "Degrees that the free camera turns per unit of mouse movement.");
core::CVar<float> CVarGamepadLookSpeed("sys.FreeCamera.GamepadLookSpeed", 120.0f,
                                       "Degrees per second that the gamepad turns the free camera.");

// Short of the vertical, where the heading is lost.
constexpr double kMaxPitchDegrees = 89.0;
// Of the horizontal part of the view direction: below it, the right vector says where it heads.
constexpr double kMinHeadingLength = 1.0e-6;

// Negative values count as 0, and so does what is not finite.
double ReadAmount(const core::CVar<float>& cvar)
{
    const float value = cvar.Get();
    return std::isfinite(value) && value > 0.0f ? static_cast<double>(value) : 0.0;
}

// Adds to the yaw and pitch of rotation, in radians, and drops its roll.
glm::dquat Turn(const glm::dquat& rotation, double yawDelta, double pitchDelta)
{
    const glm::dvec3 forward = rotation * glm::dvec3(0.0, 0.0, -1.0);
    double yaw = 0.0;
    if (std::hypot(forward.x, forward.z) > kMinHeadingLength)
    {
        yaw = std::atan2(-forward.x, -forward.z);
    }
    else
    {
        const glm::dvec3 right = rotation * glm::dvec3(1.0, 0.0, 0.0);
        yaw = std::atan2(-right.z, right.x);
    }
    const double maxPitch = glm::radians(kMaxPitchDegrees);
    const double pitch = std::clamp(std::asin(std::clamp(forward.y, -1.0, 1.0)) + pitchDelta, -maxPitch, maxPitch);
    return glm::normalize(glm::angleAxis(yaw + yawDelta, glm::dvec3(0.0, 1.0, 0.0))
                          * glm::angleAxis(pitch, glm::dvec3(1.0, 0.0, 0.0)));
}

std::size_t FindGamepad(const core::InputSystem& input)
{
    std::size_t slot = 0;
    while (slot < core::InputSystem::kMaxGamepads && !input.IsGamepadConnected(slot))
    {
        ++slot;
    }
    return slot; // Out of range reads as at rest.
}

double ReadKeys(const core::InputSystem& input, core::Key positive, core::Key negative)
{
    return (input.IsKeyDown(positive) ? 1.0 : 0.0) - (input.IsKeyDown(negative) ? 1.0 : 0.0);
}

} // namespace

FreeCameraSystem::FreeCameraSystem(core::InputSystem& input) noexcept
    : m_input(input)
{
}

std::string_view FreeCameraSystem::GetName() const noexcept
{
    return "FreeCamera";
}

void FreeCameraSystem::Update(World& world, const FrameTime& time)
{
    TransformHierarchy& transforms = world.GetTransforms();
    const bool canMove = world.IsAlive(m_target) && world.GetRegistry().all_of<TransformComponent>(m_target)
        && (!transforms.IsMobilityLocked()
            || world.GetRegistry().get<TransformComponent>(m_target).GetMobility() == Mobility::Movable);
    if (!canMove)
    {
        SetCaptured(false);
        return;
    }

    const bool isDragging = m_input.IsMouseButtonDown(core::MouseButton::Right);
    SetCaptured(isDragging);

    const std::size_t gamepad = FindGamepad(m_input);
    const auto axis = [this, gamepad](core::GamepadAxis which)
    { return static_cast<double>(m_input.GetGamepadAxis(gamepad, which)); };
    const double seconds = static_cast<double>(time.unscaledDelta);

    const double turn = glm::radians(ReadAmount(CVarGamepadLookSpeed)) * seconds;
    double yaw = -axis(core::GamepadAxis::RightX) * turn;
    double pitch = axis(core::GamepadAxis::RightY) * turn;
    double right = axis(core::GamepadAxis::LeftX);
    double forward = axis(core::GamepadAxis::LeftY);
    double up = axis(core::GamepadAxis::RightTrigger) - axis(core::GamepadAxis::LeftTrigger);
    bool isFast = m_input.IsGamepadButtonDown(gamepad, core::GamepadButton::LeftBumper);
    if (isDragging)
    {
        const glm::dvec2 mouse(m_input.GetMouseDelta());
        const double sensitivity = glm::radians(ReadAmount(CVarMouseSensitivity));
        yaw -= mouse.x * sensitivity;
        pitch -= mouse.y * sensitivity; // +Y of the mouse is down.
        right += ReadKeys(m_input, core::Key::D, core::Key::A);
        forward += ReadKeys(m_input, core::Key::W, core::Key::S);
        up += ReadKeys(m_input, core::Key::E, core::Key::Q);
        isFast = isFast || m_input.IsKeyDown(core::Key::LeftShift);
    }

    const bool isTurning = yaw != 0.0 || pitch != 0.0;
    if (!isTurning && right == 0.0 && forward == 0.0 && up == 0.0)
    {
        return;
    }

    core::WorldTransform transform = transforms.GetWorld(m_target);
    if (isTurning)
    {
        transform.m_rotation = Turn(transform.m_rotation, yaw, pitch);
    }
    glm::dvec3 direction = transform.m_rotation * glm::dvec3(right, 0.0, -forward) + glm::dvec3(0.0, up, 0.0);
    const double length = glm::length(direction);
    if (length > 1.0)
    {
        direction /= length;
    }
    const double speed = ReadAmount(CVarSpeed) * (isFast ? ReadAmount(CVarFastMultiplier) : 1.0);
    transform.m_position += direction * (speed * seconds);
    // It only fails under a parent with a scale of zero, and then it stays where it was.
    static_cast<void>(transforms.SetWorld(m_target, transform));
}

void FreeCameraSystem::OnStop(World& /*world*/)
{
    SetCaptured(false);
}

void FreeCameraSystem::SetCaptured(bool isCaptured)
{
    if (isCaptured == m_isCaptured)
    {
        return;
    }
    // What someone else captured is not of this system.
    if (isCaptured && m_input.GetCursorMode() == core::CursorMode::Captured)
    {
        return;
    }
    m_input.SetCursorMode(isCaptured ? core::CursorMode::Captured : core::CursorMode::Normal);
    m_isCaptured = isCaptured;
}

} // namespace reality::engine
