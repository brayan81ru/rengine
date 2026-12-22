#pragma once

#include <RealityEngine/Scene/FrameTime.h>

#include <string_view>

namespace reality::engine
{

class World;

// Logic that runs once per frame over the components of a World.
//
// Ownership: SystemSchedule owns it.
// Threads: every function is called on the Game Thread. A system may split its work into tasks, which must finish
// before it returns.
class ISystem
{
public:
    virtual ~ISystem() = default;

    ISystem(const ISystem&) = delete;
    ISystem& operator=(const ISystem&) = delete;

    // For the log and the profiler. Constant, and valid while the system exists.
    virtual std::string_view GetName() const noexcept = 0;

    // Once, before the first Update, in the order of the updates. The scene may be already loaded.
    virtual void OnStart(World& /*world*/) {}

    virtual void Update(World& world, const FrameTime& time) = 0;

    // Once, after the last Update, in the reverse order. Only if OnStart was called.
    virtual void OnStop(World& /*world*/) {}

protected:
    ISystem() = default;
};

} // namespace reality::engine
