#include <RealityEngine/Application/PipelineStartup.h>

#include <RealityCore/CVar/CVar.h>
#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityCore/CVar/ICVar.h>
#include <RealityRenderCore/Shaders/PipelineCreationMode.h>
#include <RealityRenderCore/Shaders/PipelineProgress.h>

#include <algorithm>
#include <cstdint>
#include <initializer_list>

namespace reality::engine
{
namespace
{

core::CVar<float> CVarScreenDelay("r.Pipelines.ScreenDelay", 0.5f,
                                  "Seconds of compiling at startup before the progress screen is shown.",
                                  core::CVarFlags::None, {.m_min = 0, .m_unit = "s"});

} // namespace

bool PipelineStartup::IsPrecompileMode()
{
    // Of the pipeline library, so by name.
    const core::ICVar* const variable = core::CVarRegistry::Get().Find("r.Pipelines.CreationMode");
    return variable == nullptr
        || variable->GetValue()
            == core::CVarValue(static_cast<std::int32_t>(rendercore::PipelineCreationMode::Precompile));
}

double PipelineStartup::GetScreenDelay()
{
    return static_cast<double>(CVarScreenDelay.Get());
}

PipelineStartup::PipelineStartup(bool isPrecompiling)
    : m_screenDelay(static_cast<double>(CVarScreenDelay.Get()))
    , m_isPrecompiling(isPrecompiling)
{
}

StartupPhase PipelineStartup::Update(const rendercore::PipelineProgress& progress, double seconds) noexcept
{
    const rendercore::PipelineProgress::Group& required = progress.Get(rendercore::PipelineUrgency::Required);
    std::uint32_t requested = required.requested;
    std::uint32_t finished = required.finished;
    StartupPhase phase = required.IsFinished() ? StartupPhase::Done : StartupPhase::Required;
    if (m_isPrecompiling)
    {
        for (const auto urgency : {rendercore::PipelineUrgency::InUse, rendercore::PipelineUrgency::Predicted})
        {
            const rendercore::PipelineProgress::Group& group = progress.Get(urgency);
            requested += group.requested;
            finished += group.finished;
            if (phase == StartupPhase::Done && !group.IsFinished())
            {
                phase = StartupPhase::Predicted;
            }
        }
    }
    const float fraction = requested != 0 ? static_cast<float>(finished) / static_cast<float>(requested) : 0.0f;
    m_fraction = phase == StartupPhase::Done ? 1.0f : std::max(m_fraction, fraction);
    m_isScreenVisible = phase != StartupPhase::Done && (m_isScreenVisible || seconds >= m_screenDelay);
    return phase;
}

} // namespace reality::engine
