// The rules of RdgPassGroup, one case each.
#include "CompiledTestGraph.h"
#include "FakeTexture.h"

#include <doctest/doctest.h>

#include <cstddef>
#include <utility>
#include <vector>

using namespace reality::rendercore;

namespace
{

// Two targets and a depth buffer that live outside of the graph, so that nothing is culled.
struct MergeGraph : CompiledTestGraph
{
    FakeTexture screenTexture;
    FakeTexture otherTexture;
    RdgTextureId screen = graph.ImportTexture("Screen", screenTexture);
    RdgTextureId other = graph.ImportTexture("Other", otherTexture);

    RdgPassBuilder Draw(const char* name, RdgTextureId target, RdgLoad load = RdgLoad::Keep)
    {
        auto pass = graph.AddPass(name, RdgPassKind::Raster);
        pass.Color({.texture = target, .load = load});
        return pass;
    }

    std::size_t CompileGroups(bool mergePasses = true)
    {
        Compile(true, mergePasses);
        return result.groups.size();
    }
};

} // namespace

TEST_CASE("Merge: consecutive raster passes with the same attachments share a group")
{
    MergeGraph test;
    test.Draw("A", test.screen, RdgLoad::Clear);
    test.Draw("B", test.screen);
    test.Draw("C", test.screen);

    CHECK(test.CompileGroups(false) == 3);
    REQUIRE(test.CompileGroups() == 1);
    CHECK(test.result.groups[0].passCount == 3);
    CHECK(test.result.groups[0].needsFullBarrier);
    CHECK(test.result.lifetimes[ToIndex(test.screen)] == RdgLifetime{0, 0});

    // The clear of the first pass moves the texture to CopyDest, so it still needs its transition.
    const auto transitions = test.TransitionsOf(0);
    REQUIRE(transitions.size() == 1);
    CHECK(transitions[0].after == nvrhi::ResourceStates::RenderTarget);
}

TEST_CASE("Merge: only raster passes")
{
    MergeGraph test;
    const RdgTextureId data = test.graph.CreateTexture("Data", CompiledTestGraph::Color());
    test.graph.AddPass("First", RdgPassKind::Compute).Write(data, RdgAccess::Uav, RdgLoad::Discard);
    test.graph.AddPass("Second", RdgPassKind::Compute)
        .Write(test.screen, RdgAccess::CopyWrite, RdgLoad::Discard)
        .Read(data);

    CHECK(test.CompileGroups() == 2);
}

TEST_CASE("Merge: neither pass may have NeverMerge nor AutomaticBarriers")
{
    for (const RdgPassFlags flags : {RdgPassFlags::NeverMerge, RdgPassFlags::AutomaticBarriers})
    {
        for (const int flagged : {0, 1})
        {
            MergeGraph test;
            for (int i = 0; i < 2; ++i)
            {
                auto pass = test.Draw("Draw", test.screen);
                if (i == flagged)
                {
                    pass.Flags(flags);
                }
            }
            CHECK(test.CompileGroups() == 2);
        }
    }
}

TEST_CASE("Merge: the attachments must be the same textures, subresources, formats, order and isReadOnly")
{
    enum class Difference
    {
        None,
        ExplicitFormat, // The one of the texture: the same.
        Texture,
        Mip,
        Slice,
        Format,
        Order,
        ReadOnly,
        Depth,
        ColorCount
    };
    for (const Difference difference :
         {Difference::None, Difference::ExplicitFormat, Difference::Texture, Difference::Mip, Difference::Slice,
          Difference::Format, Difference::Order, Difference::ReadOnly, Difference::Depth, Difference::ColorCount})
    {
        CAPTURE(static_cast<int>(difference));
        CompiledTestGraph test;
        RdgTextureDesc desc = CompiledTestGraph::Color(2);
        desc.dimension = nvrhi::TextureDimension::Texture2DArray;
        desc.arraySize = 2;
        RdgTextureDesc depthDesc = desc;
        depthDesc.format = nvrhi::Format::D32;
        const RdgTextureId a = test.graph.CreateTexture("A", desc);
        const RdgTextureId b = test.graph.CreateTexture("B", desc);
        const RdgTextureId depth = test.graph.CreateTexture("Depth", depthDesc);

        for (int i = 0; i < 2; ++i)
        {
            const bool differs = i == 1;
            RdgColorAttachment first{.texture = a, .load = RdgLoad::Discard};
            RdgColorAttachment second{.texture = b, .load = RdgLoad::Discard};
            RdgDepthAttachment depthAttachment{.texture = depth,
                                               .load = differs ? RdgLoad::Discard : RdgLoad::Clear};
            if (differs)
            {
                switch (difference)
                {
                case Difference::ExplicitFormat: first.format = nvrhi::Format::RGBA8_UNORM; break;
                case Difference::Texture: second.texture = a; second.firstSlice = 1; break;
                case Difference::Mip: first.mipLevel = 1; second.mipLevel = 1; depthAttachment.mipLevel = 1; break;
                case Difference::Slice: first.firstSlice = 1; break;
                case Difference::Format: first.format = nvrhi::Format::SRGBA8_UNORM; break;
                case Difference::Order: std::swap(first.texture, second.texture); break;
                case Difference::ReadOnly:
                    depthAttachment.load = RdgLoad::Keep;
                    depthAttachment.isReadOnly = true;
                    break;
                default: break;
                }
            }
            auto pass = test.graph.AddPass("Draw", RdgPassKind::Raster);
            pass.Color(first).Flags(RdgPassFlags::NeverCull);
            if (!differs || difference != Difference::ColorCount)
            {
                pass.Color(second);
            }
            if (!differs || difference != Difference::Depth)
            {
                pass.Depth(depthAttachment);
            }
        }

        test.Compile();

        const bool isSame = difference == Difference::None || difference == Difference::ExplicitFormat;
        CHECK(test.result.groups.size() == (isSame ? 1u : 2u));
    }
}

TEST_CASE("Merge: the second pass must not clear")
{
    CompiledTestGraph test;
    const RdgTextureId color = test.graph.CreateTexture("Color", CompiledTestGraph::Color());
    const RdgTextureId depth = test.graph.CreateTexture("Depth", CompiledTestGraph::DepthTarget());
    for (const bool clearsDepth : {false, true})
    {
        test.graph.AddPass("Draw", RdgPassKind::Raster)
            .Color({.texture = color, .load = clearsDepth ? RdgLoad::Keep : RdgLoad::Clear})
            .Depth({.texture = depth, .load = RdgLoad::Clear})
            .Flags(RdgPassFlags::NeverCull);
    }
    test.Compile();
    CHECK(test.result.groups.size() == 2);

    MergeGraph colors;
    colors.Draw("First", colors.screen, RdgLoad::Clear);
    colors.Draw("Second", colors.screen, RdgLoad::Clear).Flags(RdgPassFlags::NeverCull);
    colors.Compile(false);
    CHECK(colors.result.groups.size() == 2);
}

TEST_CASE("Merge: the second pass must not need a barrier for what the group already uses")
{
    enum class Use
    {
        Read,
        Write,
        OtherLayout // A read that cannot be combined with ShaderRead.
    };
    struct Case
    {
        Use first;
        Use second;
        bool merges;
    };
    for (const Case& c : {Case{Use::Read, Use::Read, true}, Case{Use::Read, Use::Write, false},
                          Case{Use::Write, Use::Read, false}, Case{Use::Write, Use::Write, false},
                          Case{Use::Read, Use::OtherLayout, false}})
    {
        CAPTURE(static_cast<int>(c.first));
        CAPTURE(static_cast<int>(c.second));
        MergeGraph test;
        FakeTexture dataTexture;
        const RdgTextureId data = test.graph.ImportTexture("Data", dataTexture);
        for (const Use use : {c.first, c.second})
        {
            auto pass = test.Draw("Draw", test.screen);
            if (use == Use::Write)
            {
                pass.Write(data, RdgAccess::Uav, RdgLoad::Keep);
            }
            else
            {
                pass.Read(data, use == Use::Read ? RdgAccess::PixelShaderRead : RdgAccess::CopyRead);
            }
        }

        CHECK(test.CompileGroups() == (c.merges ? 1u : 2u));
    }
}

TEST_CASE("Merge: the reads that follow share the transition at the start of the group")
{
    MergeGraph test;
    FakeTexture dataTexture(nvrhi::ResourceStates::CopyDest);
    const RdgTextureId data = test.graph.ImportTexture("Data", dataTexture);
    test.Draw("First", test.screen).Read(data, RdgAccess::PixelShaderRead);
    test.Draw("Second", test.screen).Read(data, RdgAccess::NonPixelShaderRead);

    REQUIRE(test.CompileGroups() == 1);
    for (const RdgTransition& transition : test.TransitionsOf(0))
    {
        if (transition.resource == ToIndex(data))
        {
            CHECK(transition.after == (nvrhi::ResourceStates::PixelShaderResource |
                                       nvrhi::ResourceStates::NonPixelShaderResource));
        }
    }
    CHECK(test.TransitionsOf(0).size() == 2);
}

TEST_CASE("Merge: transitions and full barriers of other resources move to the start of the group")
{
    MergeGraph test;
    const RdgTextureId data = test.graph.CreateTexture("Data", CompiledTestGraph::Color());
    test.Draw("Before", test.other);
    test.graph.AddPass("Produce", RdgPassKind::Compute).Write(data, RdgAccess::Uav, RdgLoad::Discard);
    test.Draw("First", test.screen);
    test.Draw("Second", test.screen).Read(data);
    // Declared last: written again in the same state, so it needs a full barrier.
    auto last = test.graph.AddPass("Last", RdgPassKind::Raster);
    last.Color({.texture = test.screen}).Color({.texture = test.other});

    test.Compile();

    REQUIRE(test.result.groups.size() == 4);
    const RdgPassGroup& merged = test.result.groups[2];
    CHECK(merged.passCount == 2);
    bool hasData = false;
    for (const RdgTransition& transition : test.TransitionsOf(2))
    {
        hasData = hasData || transition.resource == ToIndex(data);
    }
    CHECK(hasData);
    CHECK(test.result.groups[3].needsFullBarrier);
}

TEST_CASE("Merge: only the subresources that the group uses count")
{
    CompiledTestGraph test;
    FakeTexture screenTexture;
    const RdgTextureId screen = test.graph.ImportTexture("Screen", screenTexture);
    const RdgTextureId chain = test.graph.CreateTexture("Chain", CompiledTestGraph::Color(2));
    test.graph.AddPass("Source", RdgPassKind::Compute)
        .Write(chain, RdgAccess::Uav, RdgLoad::Discard, {0, 1, 0, 1});
    test.graph.AddPass("First", RdgPassKind::Raster).Color({.texture = screen});
    test.graph.AddPass("Second", RdgPassKind::Raster)
        .Read(chain, RdgAccess::PixelShaderRead, {0, 1, 0, 1})
        .Color({.texture = screen});

    test.Compile();

    CHECK(test.result.groups.size() == 2);
}

TEST_CASE("Merge: a ready pass that can be merged goes before the ones declared earlier")
{
    MergeGraph test;
    const RdgTextureId data = test.graph.CreateTexture("Data", CompiledTestGraph::Color());
    auto first = test.Draw("First", test.screen);
    const RdgPassId firstId = first.GetId();
    auto apart = test.Draw("Apart", test.other);
    const RdgPassId apartId = apart.GetId();
    auto second = test.Draw("Second", test.screen);
    const RdgPassId secondId = second.GetId();
    // Depends on Apart, so it cannot move before it.
    auto produce = test.graph.AddPass("Produce", RdgPassKind::Compute);
    produce.Read(test.other).Write(data, RdgAccess::Uav, RdgLoad::Discard);
    const RdgPassId produceId = produce.GetId();
    auto blocked = test.Draw("Blocked", test.screen);
    blocked.Read(data);
    const RdgPassId blockedId = blocked.GetId();

    test.Compile(true, false);
    CHECK(test.result.passes == std::vector{firstId, apartId, secondId, produceId, blockedId});
    CHECK(test.result.groups.size() == 5);

    test.Compile();
    CHECK(test.result.passes == std::vector{firstId, secondId, apartId, produceId, blockedId});
    CHECK(test.result.groups.size() == 4);
}
