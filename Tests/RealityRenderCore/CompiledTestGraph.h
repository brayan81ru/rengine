#pragma once

#include <RealityRenderCore/RDG/RdgCompileOptions.h>
#include <RealityRenderCore/RDG/RdgCompiledGraph.h>
#include <RealityRenderCore/RDG/RdgCompiler.h>
#include <RealityRenderCore/RDG/RenderGraph.h>

#include <algorithm>
#include <vector>

// A graph with its compilation, and the descriptions that most tests share.
struct CompiledTestGraph
{
    reality::rendercore::RenderGraph graph;
    reality::rendercore::RdgCompiler compiler;
    reality::rendercore::RdgCompiledGraph result;

    void Compile(bool cullPasses = true, bool mergePasses = true)
    {
        compiler.Compile(graph, {cullPasses, mergePasses}, result);
    }

    static reality::rendercore::RdgTextureDesc Color(std::uint32_t mipLevels = 1)
    {
        reality::rendercore::RdgTextureDesc desc;
        desc.width = 64;
        desc.height = 64;
        desc.mipLevels = mipLevels;
        desc.format = nvrhi::Format::RGBA8_UNORM;
        return desc;
    }

    static reality::rendercore::RdgTextureDesc DepthTarget()
    {
        reality::rendercore::RdgTextureDesc desc = Color();
        desc.format = nvrhi::Format::D32;
        return desc;
    }

    bool Runs(const reality::rendercore::RdgPassBuilder& pass) const
    {
        return std::find(result.passes.begin(), result.passes.end(), pass.GetId()) != result.passes.end();
    }

    // The transitions of a group, copied.
    std::vector<reality::rendercore::RdgTransition> TransitionsOf(std::size_t group) const
    {
        const auto span = result.GetTransitions(result.groups.at(group));
        return {span.begin(), span.end()};
    }
};
