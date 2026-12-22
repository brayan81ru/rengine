#include "CompiledTestGraph.h"
#include "FakeBuffer.h"
#include "FakeTexture.h"

#include <RealityRenderCore/RDG/RdgAccessRules.h>

#include <doctest/doctest.h>

using namespace reality::rendercore;
using States = nvrhi::ResourceStates;

namespace
{

constexpr States kDiscarded = RdgAccessRules::kDiscardedState;

RdgPassBuilder AddKept(CompiledTestGraph& test, RdgPassKind kind = RdgPassKind::Compute)
{
    auto pass = test.graph.AddPass("Pass", kind);
    pass.Flags(RdgPassFlags::NeverCull);
    return pass;
}

} // namespace

TEST_CASE("Consecutive reads share one transition to all their states")
{
    CompiledTestGraph test;
    const RdgTextureId color = test.graph.CreateTexture("Color", CompiledTestGraph::Color());
    AddKept(test).Write(color, RdgAccess::Uav, RdgLoad::Discard);
    AddKept(test).Read(color, RdgAccess::PixelShaderRead);
    AddKept(test).Read(color, RdgAccess::NonPixelShaderRead);
    AddKept(test).Read(color, RdgAccess::CopyRead); // Another layout.

    test.Compile();

    REQUIRE(test.TransitionsOf(0).size() == 1);
    CHECK(test.TransitionsOf(0)[0].before == kDiscarded);
    CHECK(test.TransitionsOf(0)[0].after == States::UnorderedAccess);
    REQUIRE(test.TransitionsOf(1).size() == 1);
    CHECK(test.TransitionsOf(1)[0].before == States::UnorderedAccess);
    CHECK(test.TransitionsOf(1)[0].after == States::ShaderResource);
    CHECK(test.TransitionsOf(2).empty());
    REQUIRE(test.TransitionsOf(3).size() == 1);
    CHECK(test.TransitionsOf(3)[0].after == States::CopySource);
    CHECK(test.result.groups[0].needsFullBarrier);
    CHECK_FALSE(test.result.groups[1].needsFullBarrier);
    CHECK_FALSE(test.result.groups[3].needsFullBarrier);
}

TEST_CASE("A read-only depth target that is also sampled stays in one state")
{
    CompiledTestGraph test;
    const RdgTextureId depth = test.graph.CreateTexture("Depth", CompiledTestGraph::DepthTarget());
    AddKept(test, RdgPassKind::Raster).Depth({.texture = depth, .load = RdgLoad::Clear});
    AddKept(test, RdgPassKind::Raster).Depth({.texture = depth, .isReadOnly = true}).Read(depth);
    AddKept(test).Read(depth);

    test.Compile();

    REQUIRE(test.TransitionsOf(1).size() == 1);
    CHECK(test.TransitionsOf(1)[0].before == States::DepthWrite);
    CHECK(test.TransitionsOf(1)[0].after == (States::ShaderResource | States::DepthRead));
    CHECK(test.TransitionsOf(2).empty());
}

TEST_CASE("What follows a read-only depth attachment needs a full barrier, also without a transition")
{
    CompiledTestGraph test;
    const RdgTextureId depth = test.graph.CreateTexture("Depth", CompiledTestGraph::DepthTarget());
    AddKept(test, RdgPassKind::Raster).Depth({.texture = depth, .load = RdgLoad::Clear});
    AddKept(test, RdgPassKind::Raster).Depth({.texture = depth, .isReadOnly = true});
    AddKept(test).Read(depth, RdgAccess::CopyRead);
    AddKept(test).Read(depth, RdgAccess::CopyRead);

    test.Compile();

    CHECK_FALSE(test.result.groups[1].needsFullBarrier);
    CHECK(test.result.groups[2].needsFullBarrier);
    CHECK_FALSE(test.result.groups[3].needsFullBarrier);
}

TEST_CASE("A read-only depth attachment after reads in its state needs a full barrier for its store")
{
    CompiledTestGraph test;
    const RdgTextureId depth = test.graph.CreateTexture("Depth", CompiledTestGraph::DepthTarget());
    AddKept(test, RdgPassKind::Raster).Depth({.texture = depth, .load = RdgLoad::Clear});
    AddKept(test).Read(depth);
    AddKept(test, RdgPassKind::Raster).Depth({.texture = depth, .isReadOnly = true});
    AddKept(test).Read(depth);

    test.Compile();

    CHECK(test.TransitionsOf(2).empty());
    CHECK_FALSE(test.result.groups[1].needsFullBarrier);
    CHECK(test.result.groups[2].needsFullBarrier);
    CHECK(test.TransitionsOf(3).empty());
    CHECK(test.result.groups[3].needsFullBarrier);
}

TEST_CASE("A write repeated in the same state needs a full barrier, except with UAV")
{
    CompiledTestGraph test;
    const RdgBufferId copied = test.graph.CreateBuffer("Copied", {.byteSize = 64});
    const RdgBufferId computed = test.graph.CreateBuffer("Computed", {.byteSize = 64});
    AddKept(test).Write(copied, RdgAccess::CopyWrite, RdgLoad::Discard);
    AddKept(test).Write(computed, RdgAccess::Uav, RdgLoad::Discard);
    AddKept(test).Write(computed, RdgAccess::Uav, RdgLoad::Keep);
    AddKept(test).Write(copied, RdgAccess::CopyWrite, RdgLoad::Keep);

    test.Compile();

    CHECK_FALSE(test.result.groups[1].needsFullBarrier);
    CHECK_FALSE(test.result.groups[2].needsFullBarrier);
    REQUIRE(test.TransitionsOf(2).size() == 1);
    CHECK(test.TransitionsOf(2)[0].before == States::UnorderedAccess);
    CHECK(test.TransitionsOf(2)[0].after == States::UnorderedAccess);
    CHECK(test.result.groups[3].needsFullBarrier);
    CHECK(test.TransitionsOf(3).empty());
}

TEST_CASE("A clear goes through CopyDest, so the attachment has a transition again")
{
    CompiledTestGraph test;
    const RdgTextureId color = test.graph.CreateTexture("Color", CompiledTestGraph::Color());
    AddKept(test, RdgPassKind::Raster).Color({.texture = color, .load = RdgLoad::Clear});
    AddKept(test, RdgPassKind::Raster).Color({.texture = color, .load = RdgLoad::Clear});

    test.Compile();

    REQUIRE(test.TransitionsOf(0).size() == 1);
    CHECK(test.TransitionsOf(0)[0].before == kDiscarded);
    REQUIRE(test.TransitionsOf(1).size() == 1);
    CHECK(test.TransitionsOf(1)[0].before == States::CopyDest);
    CHECK(test.TransitionsOf(1)[0].after == States::RenderTarget);
}

TEST_CASE("Subresources with the same change are joined in one range")
{
    CompiledTestGraph test;
    RdgTextureDesc desc = CompiledTestGraph::Color(3);
    desc.dimension = nvrhi::TextureDimension::Texture2DArray;
    desc.arraySize = 4;
    const RdgTextureId array = test.graph.CreateTexture("Array", desc);
    AddKept(test).Write(array, RdgAccess::Uav, RdgLoad::Discard);
    AddKept(test).Read(array, RdgAccess::ShaderRead, {1, 1, 1, 2});

    test.Compile();

    REQUIRE(test.TransitionsOf(0).size() == 1);
    CHECK(test.TransitionsOf(0)[0].subresources == nvrhi::TextureSubresourceSet(0, 3, 0, 4));
    REQUIRE(test.TransitionsOf(1).size() == 1);
    CHECK(test.TransitionsOf(1)[0].subresources == nvrhi::TextureSubresourceSet(1, 1, 1, 2));
}

TEST_CASE("Imported resources start in their known or initial state")
{
    CompiledTestGraph test;
    FakeTexture tracked(States::ShaderResource);
    FakeTexture manual(States::Unknown);
    const RdgTextureId a = test.graph.ImportTexture("Tracked", tracked);
    const RdgTextureId b = test.graph.ImportTexture("Manual", manual, {States::CopySource, States::Present});
    AddKept(test).Read(a).Read(b);

    test.Compile();

    // The first use always has a transition: NVRHI may not know the initial state of a new resource.
    const auto transitions = test.TransitionsOf(0);
    REQUIRE(transitions.size() == 2);
    CHECK(transitions[0].before == States::ShaderResource);
    CHECK(transitions[1].before == States::CopySource);
}

TEST_CASE("After a pass with automatic barriers the state is unknown")
{
    CompiledTestGraph test;
    const RdgBufferId data = test.graph.CreateBuffer("Data", {.byteSize = 64});
    AddKept(test).Write(data, RdgAccess::CopyWrite, RdgLoad::Discard).Flags(RdgPassFlags::AutomaticBarriers);
    AddKept(test).Write(data, RdgAccess::CopyWrite, RdgLoad::Keep).Flags(RdgPassFlags::AutomaticBarriers);
    AddKept(test).Read(data);

    test.Compile();

    REQUIRE(test.TransitionsOf(1).size() == 1);
    CHECK(test.TransitionsOf(1)[0].before == States::Unknown);
    CHECK(test.result.groups[1].needsFullBarrier);
    REQUIRE(test.TransitionsOf(2).size() == 1);
    CHECK(test.TransitionsOf(2)[0].before == States::Unknown);
    CHECK_FALSE(test.result.groups[2].needsFullBarrier);
}
