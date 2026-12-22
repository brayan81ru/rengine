#pragma once

#include <RealityRenderCore/RDG/RdgDependency.h>
#include <RealityRenderCore/RDG/RdgLifetime.h>
#include <RealityRenderCore/RDG/RdgPassGroup.h>
#include <RealityRenderCore/RDG/RdgPassId.h>
#include <RealityRenderCore/RDG/RdgTransition.h>

#include <cstdint>
#include <span>
#include <vector>

namespace reality::rendercore
{

// The result of RdgCompiler: what to run and in which order. Only data, without GPU objects.
//
// Ownership: whoever compiles. Reuse it, so that the arrays keep their memory.
// Lifetime: valid while the graph it comes from does not change.
struct RdgCompiledGraph
{
    std::vector<RdgPassId> passes;       // The ones that run, in order.
    std::vector<RdgPassGroup> groups;    // Cover passes, in order and without gaps.
    std::vector<RdgTransition> transitions; // Grouped by group.
    std::vector<RdgLifetime> lifetimes;  // One for each resource of the graph, imported ones too.
    // Between passes that run, without duplicates, sorted by after and before. Not every indirect one: only
    // with the last writer, and with the readers since then.
    std::vector<RdgDependency> dependencies;
    std::uint32_t culledPassCount = 0;

    std::span<const RdgPassId> GetPasses(const RdgPassGroup& group) const noexcept
    {
        return std::span(passes).subspan(group.firstPass, group.passCount);
    }

    std::span<const RdgTransition> GetTransitions(const RdgPassGroup& group) const noexcept
    {
        return std::span(transitions).subspan(group.firstTransition, group.transitionCount);
    }
};

} // namespace reality::rendercore
