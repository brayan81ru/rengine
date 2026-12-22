#pragma once

#include <RealityEngine/Scene/ISystem.h>

#include <functional>
#include <string>
#include <string_view>
#include <vector>

// Writes "name:event" in a list shared with other systems.
class RecordingSystem final : public reality::engine::ISystem
{
public:
    using Action = std::function<void(reality::engine::World&)>;

    // log must outlive it. action: run by Update, may be empty.
    RecordingSystem(std::string name, std::vector<std::string>& log, Action action = {});
    ~RecordingSystem() override;

    std::string_view GetName() const noexcept override;
    void OnStart(reality::engine::World& world) override;
    void Update(reality::engine::World& world, const reality::engine::FrameTime& time) override;
    void OnStop(reality::engine::World& world) override;

private:
    std::string m_name;
    std::vector<std::string>& m_log;
    Action m_action;
};
