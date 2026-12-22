#include "CompiledTestGraph.h"
#include "FakeTexture.h"

#include "../RealityCore/AllocationCounter.h"

#include <doctest/doctest.h>

using namespace reality::rendercore;

namespace
{

void Declare(RenderGraph& graph, nvrhi::ITexture& screenTexture)
{
    graph.Reset();
    const RdgTextureId screen = graph.ImportTexture("Screen", screenTexture);
    const RdgTextureId lit = graph.CreateTexture("Lit", CompiledTestGraph::Color());
    const RdgBufferId data = graph.CreateBuffer("Data", {.byteSize = 64});
    graph.AddPass("Clear", RdgPassKind::Raster).Color({.texture = lit, .load = RdgLoad::Clear});
    graph.AddPass("Compute", RdgPassKind::Compute)
        .Read(lit, RdgAccess::NonPixelShaderRead, {0, 1, 0, 1})
        .Write(data, RdgAccess::Uav, RdgLoad::Discard);
    graph.AddPass("Draw", RdgPassKind::Raster)
        .Read(data)
        .Read(lit)
        .Color({.texture = screen, .load = RdgLoad::Discard})
        .Execute([lit](const RdgPassContext&) { static_cast<void>(lit); });
    // Merged with the previous one.
    graph.AddPass("DrawMore", RdgPassKind::Raster).Color({.texture = screen});
}

} // namespace

TEST_CASE("Repeating a graph allocates nothing")
{
    CompiledTestGraph test;
    FakeTexture screen;
    for (int frame = 0; frame < 2; ++frame)
    {
        Declare(test.graph, screen);
        test.Compile();
    }

    const std::size_t before = AllocationCounter::GetCount();
    Declare(test.graph, screen);
    test.Compile();
    CHECK(AllocationCounter::GetCount() == before);
    CHECK(test.result.passes.size() == 4);
    CHECK(test.result.groups.size() == 3);
}
