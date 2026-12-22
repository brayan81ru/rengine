#include "CompiledTestGraph.h"
#include "FakeTexture.h"

#include <doctest/doctest.h>

using namespace reality::rendercore;

TEST_CASE("A chain that nobody consumes is culled, and one that ends in an imported resource runs")
{
    CompiledTestGraph test;
    FakeTexture screenTexture;
    const RdgTextureId screen = test.graph.ImportTexture("Screen", screenTexture);
    const RdgTextureId lit = test.graph.CreateTexture("Lit", CompiledTestGraph::Color());
    const RdgTextureId lost = test.graph.CreateTexture("Lost", CompiledTestGraph::Color());
    const RdgTextureId lostToo = test.graph.CreateTexture("LostToo", CompiledTestGraph::Color());

    auto lighting = test.graph.AddPass("Lighting", RdgPassKind::Raster);
    lighting.Color({.texture = lit, .load = RdgLoad::Discard});
    const RdgPassId lightingId = lighting.GetId();
    auto first = test.graph.AddPass("Unused", RdgPassKind::Compute);
    first.Write(lost, RdgAccess::Uav, RdgLoad::Discard);
    const RdgPassId firstId = first.GetId();
    test.graph.AddPass("UnusedToo", RdgPassKind::Compute)
        .Read(lost)
        .Write(lostToo, RdgAccess::Uav, RdgLoad::Discard);
    auto present = test.graph.AddPass("Present", RdgPassKind::Raster);
    present.Read(lit, RdgAccess::PixelShaderRead).Color({.texture = screen, .load = RdgLoad::Discard});

    test.Compile();

    REQUIRE(test.result.passes.size() == 2);
    CHECK(test.result.passes[0] == lightingId);
    CHECK(test.result.passes[1] == present.GetId());
    CHECK(test.result.culledPassCount == 2);
    CHECK_FALSE(test.result.lifetimes[ToIndex(lost)].IsUsed());
    CHECK(test.result.lifetimes[ToIndex(lit)] == RdgLifetime{0, 1});

    test.Compile(false);
    CHECK(test.result.passes.size() == 4);
    CHECK(test.result.passes[1] == firstId);
    CHECK(test.result.culledPassCount == 0);
}

TEST_CASE("NeverCull runs a pass, and also the ones it needs")
{
    CompiledTestGraph test;
    const RdgTextureId data = test.graph.CreateTexture("Data", CompiledTestGraph::Color());
    test.graph.AddPass("Produce", RdgPassKind::Compute).Write(data, RdgAccess::Uav, RdgLoad::Discard);
    test.graph.AddPass("Readback", RdgPassKind::Copy)
        .Read(data, RdgAccess::CopyRead)
        .Flags(RdgPassFlags::NeverCull);

    test.Compile();

    CHECK(test.result.passes.size() == 2);
}

TEST_CASE("Contents replaced with Clear or Discard before anyone uses them do not keep their pass")
{
    for (const RdgLoad load : {RdgLoad::Discard, RdgLoad::Clear, RdgLoad::Keep})
    {
        CompiledTestGraph test;
        FakeTexture screenTexture;
        const RdgTextureId screen = test.graph.ImportTexture("Screen", screenTexture);
        auto first = test.graph.AddPass("First", RdgPassKind::Raster);
        first.Color({.texture = screen, .load = RdgLoad::Discard});
        const RdgPassId firstId = first.GetId();
        test.graph.AddPass("Second", RdgPassKind::Raster).Color({.texture = screen, .load = load});

        test.Compile();

        CHECK(test.result.passes.size() == (load == RdgLoad::Keep ? 2u : 1u));
        CHECK((test.result.passes.front() == firstId) == (load == RdgLoad::Keep));
    }
}

TEST_CASE("Only the mip level that is overwritten loses its producer")
{
    CompiledTestGraph test;
    FakeTexture screenTexture;
    const RdgTextureId screen = test.graph.ImportTexture("Screen", screenTexture);
    const RdgTextureId chain = test.graph.CreateTexture("Chain", CompiledTestGraph::Color(2));
    test.graph.AddPass("Mip0", RdgPassKind::Compute)
        .Write(chain, RdgAccess::Uav, RdgLoad::Discard, {0, 1, 0, 1});
    test.graph.AddPass("Mip1", RdgPassKind::Compute)
        .Write(chain, RdgAccess::Uav, RdgLoad::Discard, {1, 1, 0, 1});
    test.graph.AddPass("Mip1Again", RdgPassKind::Compute)
        .Write(chain, RdgAccess::Uav, RdgLoad::Discard, {1, 1, 0, 1});
    test.graph.AddPass("Use", RdgPassKind::Raster).Read(chain).Color({.texture = screen});

    test.Compile();

    CHECK(test.result.passes.size() == 3);
    CHECK(test.result.culledPassCount == 1);
}

TEST_CASE("The declaration with the builder and a function, as in the example of RenderGraph")
{
    CompiledTestGraph test;
    FakeTexture screenTexture;
    const RdgTextureId screen = test.graph.ImportTexture("Screen", screenTexture);
    int calls = 0;
    test.graph.AddPass("Draw", RdgPassKind::Raster)
        .Color({.texture = screen, .load = RdgLoad::Discard})
        .Execute([&calls](const RdgPassContext&) { ++calls; });

    test.Compile();

    CHECK(test.result.passes.size() == 1);
    CHECK(static_cast<bool>(test.graph.GetPasses()[0].function));
    CHECK(calls == 0);
}
