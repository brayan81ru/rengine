#pragma once

#include <RealityRenderCore/Shaders/PipelineStatus.h>

namespace reality::renderer
{

// The status of several pipelines that are only useful together. See IMaterialPass::GetProgramStatus.
class ProgramStatus
{
public:
    ProgramStatus() = delete;

    // Failed if one is, Pending if one is, and otherwise Ready.
    static constexpr rendercore::PipelineStatus Combine(rendercore::PipelineStatus a,
                                                        rendercore::PipelineStatus b) noexcept
    {
        using rendercore::PipelineStatus;
        if (a == PipelineStatus::Failed || b == PipelineStatus::Failed)
        {
            return PipelineStatus::Failed;
        }
        return a == PipelineStatus::Pending ? a : b;
    }
};

} // namespace reality::renderer
