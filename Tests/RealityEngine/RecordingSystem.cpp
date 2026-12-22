#include "RecordingSystem.h"

#include <utility>

RecordingSystem::RecordingSystem(std::string name, std::vector<std::string>& log, Action action)
    : m_name(std::move(name))
    , m_log(log)
    , m_action(std::move(action))
{
}

RecordingSystem::~RecordingSystem()
{
    m_log.push_back(m_name + ":destroy");
}

std::string_view RecordingSystem::GetName() const noexcept
{
    return m_name;
}

void RecordingSystem::OnStart(reality::engine::World&)
{
    m_log.push_back(m_name + ":start");
}

void RecordingSystem::Update(reality::engine::World& world, const reality::engine::FrameTime&)
{
    m_log.push_back(m_name + ":update");
    if (m_action)
    {
        m_action(world);
    }
}

void RecordingSystem::OnStop(reality::engine::World&)
{
    m_log.push_back(m_name + ":stop");
}
