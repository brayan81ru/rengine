#pragma once

#include <RealityEngine/Scene/ISystem.h>
#include <RealityEngine/Scene/SystemPhase.h>

#include <array>
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

namespace reality::engine
{

// The systems of a game and the order in which they run: by phase, then by order, from lower to higher, and for
// equal ones by the call to Add. It depends on nothing else, so it is the same in every run and platform.
//
// One after the other: a system sees everything that the previous ones did. The parallelism is inside each one.
//
// Ownership: owns the systems.
// Lifetime: the World given to Start must outlive it, or Stop must be called first.
// Threads: the Game Thread.
class SystemSchedule
{
public:
    SystemSchedule() = default;

    // Asserts that it is stopped. Destroys the systems in the reverse of their order.
    ~SystemSchedule();

    SystemSchedule(const SystemSchedule&) = delete;
    SystemSchedule& operator=(const SystemSchedule&) = delete;

    // Only while stopped (asserted). system: not null (asserted). Returns it, valid until the schedule is
    // destroyed.
    ISystem& Add(std::unique_ptr<ISystem> system, SystemPhase phase, std::int32_t order = 0);

    void Start(World& world);
    void Stop(World& world);
    bool IsStarted() const noexcept { return m_isStarted; }

    // Between Start and Stop (asserted).
    void Run(SystemPhase phase, World& world, const FrameTime& time);

    // In the order in which they run, for the log and the tests.
    std::vector<std::string_view> GetNames() const;

private:
    struct Entry
    {
        std::unique_ptr<ISystem> system;
        std::int32_t order = 0;
    };

    std::array<std::vector<Entry>, kSystemPhaseCount> m_phases; // Each one sorted.
    bool m_isStarted = false;
};

} // namespace reality::engine
