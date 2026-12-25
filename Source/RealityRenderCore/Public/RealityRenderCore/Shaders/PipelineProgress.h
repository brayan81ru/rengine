#pragma once

#include <RealityRenderCore/Shaders/PipelineUrgency.h>

#include <array>
#include <cstdint>

namespace reality::rendercore
{

// How far a PipelineLibrary is. Different pipelines of all kinds, each one in its current urgency.
struct PipelineProgress
{
    struct Group
    {
        std::uint32_t requested = 0;
        std::uint32_t finished = 0; // Ready or Failed.
        std::uint32_t failed = 0;

        bool IsFinished() const noexcept { return finished == requested; }
    };

    std::array<Group, kPipelineUrgencyCount> groups{}; // By PipelineUrgency.

    // Of the finished ones, by their PipelineKey: whether rhi::PipelineCacheFile already had them. A run after another one
    // without changes has compiled at zero.
    std::uint32_t known = 0;
    std::uint32_t compiled = 0;

    const Group& Get(PipelineUrgency urgency) const noexcept { return groups[static_cast<std::size_t>(urgency)]; }
};

} // namespace reality::rendercore
