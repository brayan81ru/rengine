#include "CompiledTestGraph.h"
#include "FakeTexture.h"

#include "../RealityCore/ScopedAssertRecorder.h"

#include <doctest/doctest.h>

using namespace reality::rendercore;

TEST_CASE("Mistakes in the declaration are asserted and ignored")
{
    CompiledTestGraph test;
    const RdgTextureId color = test.graph.CreateTexture("Color", CompiledTestGraph::Color());
    const RdgBufferId data = test.graph.CreateBuffer("Data", {.byteSize = 64});
    auto pass = test.graph.AddPass("Pass", RdgPassKind::Compute);
    pass.Read(color);

    const ScopedAssertRecorder asserts;
    pass.Write(color, RdgAccess::Uav, RdgLoad::Discard); // Read and written by the same pass.
    pass.Read(color, RdgAccess::CopyRead);               // Reads of different layouts.
    pass.Read(color, RdgAccess::Uav);                    // A write access in Read.
    pass.Write(data, RdgAccess::CopyRead, RdgLoad::Keep);
    pass.Write(data, RdgAccess::CopyWrite, RdgLoad::Clear);
    pass.Read(data, RdgAccess::ResolveRead);             // Only for textures.
    pass.Read(color, RdgAccess::VertexRead);             // Only for buffers.
    pass.Color({.texture = color});                      // Not a raster pass.
    CHECK(asserts.GetCount() == 8);
    CHECK(test.graph.GetPasses()[0].accessCount == 1);

    test.graph.AddPass("Next", RdgPassKind::Compute);
    pass.Read(data); // The builder of a previous pass.
    CHECK(asserts.GetCount() == 9);
}

TEST_CASE("Importing twice and states that do not match the resource are asserted")
{
    CompiledTestGraph test;
    FakeTexture tracked;
    const RdgTextureId first = test.graph.ImportTexture("Once", tracked);

    const ScopedAssertRecorder asserts;
    CHECK(test.graph.ImportTexture("Twice", tracked) == first);
    CHECK(asserts.GetCount() == 1);
    FakeTexture manual(nvrhi::ResourceStates::Unknown);
    static_cast<void>(test.graph.ImportTexture("NoStates", manual));
    CHECK(asserts.GetCount() == 2);
}

TEST_CASE("Reading a transient resource that nobody wrote is asserted")
{
    CompiledTestGraph test;
    const RdgTextureId color = test.graph.CreateTexture("Color", CompiledTestGraph::Color());
    test.graph.AddPass("Read", RdgPassKind::Compute).Read(color).Flags(RdgPassFlags::NeverCull);

    const ScopedAssertRecorder asserts;
    test.Compile();

    CHECK(asserts.GetCount() == 1);
    CHECK(test.result.passes.size() == 1);
}
