#include <RealityEngine/Scene/SystemSchedule.h>

#include <RealityCore/Assert/Assert.h>

#include <algorithm>
#include <cstddef>
#include <ranges>
#include <utility>

namespace reality::engine
{

SystemSchedule::~SystemSchedule()
{
    REALITY_ASSERT_MSG(!m_isStarted, "Stop the schedule before destroying it");
    for (auto& phase : m_phases | std::views::reverse)
    {
        while (!phase.empty())
        {
            phase.pop_back();
        }
    }
}

ISystem& SystemSchedule::Add(std::unique_ptr<ISystem> system, SystemPhase phase, std::int32_t order)
{
    REALITY_ASSERT(!m_isStarted);
    REALITY_ASSERT(system != nullptr);
    REALITY_ASSERT(phase < SystemPhase::Count);

    ISystem& result = *system;
    const std::size_t index = std::min(static_cast<std::size_t>(phase), kSystemPhaseCount - 1);
    std::vector<Entry>& entries = m_phases[index];
    // After those with the same order: ties keep the order of the calls.
    const auto position = std::ranges::upper_bound(entries, order, {}, &Entry::order);
    entries.insert(position, Entry{std::move(system), order});
    return result;
}

void SystemSchedule::Start(World& world)
{
    REALITY_ASSERT(!m_isStarted);
    if (m_isStarted)
    {
        return;
    }
    m_isStarted = true;
    for (const auto& phase : m_phases)
    {
        for (const Entry& entry : phase)
        {
            entry.system->OnStart(world);
        }
    }
}

void SystemSchedule::Stop(World& world)
{
    if (!m_isStarted)
    {
        return;
    }
    for (const auto& phase : m_phases | std::views::reverse)
    {
        for (const Entry& entry : phase | std::views::reverse)
        {
            entry.system->OnStop(world);
        }
    }
    m_isStarted = false;
}

void SystemSchedule::Run(SystemPhase phase, World& world, const FrameTime& time)
{
    REALITY_ASSERT(m_isStarted);
    REALITY_ASSERT(phase < SystemPhase::Count);
    if (!m_isStarted || phase >= SystemPhase::Count)
    {
        return;
    }
    for (const Entry& entry : m_phases[static_cast<std::size_t>(phase)])
    {
        entry.system->Update(world, time);
    }
}

std::vector<std::string_view> SystemSchedule::GetNames() const
{
    std::vector<std::string_view> names;
    for (const auto& phase : m_phases)
    {
        for (const Entry& entry : phase)
        {
            names.push_back(entry.system->GetName());
        }
    }
    return names;
}

} // namespace reality::engine
