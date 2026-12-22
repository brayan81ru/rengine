#include "CompiledTestGraph.h"
#include "FakeBuffer.h"

#include <doctest/doctest.h>

#include <vector>

using namespace reality::rendercore;

namespace
{

RdgDependency Edge(std::uint32_t before, std::uint32_t after)
{
    return {static_cast<RdgPassId>(before), static_cast<RdgPassId>(after)};
}

} // namespace

TEST_CASE("Writes order the reads after and before them, and the other writes")
{
    CompiledTestGraph test;
    FakeBuffer external;
    const RdgBufferId data = test.graph.ImportBuffer("Data", external);
    const auto add = [&](RdgAccess access) {
        auto pass = test.graph.AddPass("Pass", RdgPassKind::Compute);
        pass.Flags(RdgPassFlags::NeverCull);
        if (IsWrite(access))
        {
            pass.Write(data, access, RdgLoad::Keep);
        }
        else
        {
            pass.Read(data, access);
        }
    };
    add(RdgAccess::Uav);        // 0
    add(RdgAccess::ShaderRead); // 1: after the write.
    add(RdgAccess::CopyRead);   // 2: after the write, not after the other read.
    add(RdgAccess::CopyWrite);  // 3: after the write and both reads.
    add(RdgAccess::Uav);        // 4: after the last write only.

    test.Compile();

    const std::vector<RdgDependency> expected{Edge(0, 1), Edge(0, 2), Edge(0, 3),
                                              Edge(1, 3), Edge(2, 3), Edge(3, 4)};
    CHECK(test.result.dependencies == expected);
}

TEST_CASE("Mip levels are independent")
{
    CompiledTestGraph test;
    const RdgTextureId chain = test.graph.CreateTexture("Chain", CompiledTestGraph::Color(3));
    const auto add = [&]() {
        auto pass = test.graph.AddPass("Pass", RdgPassKind::Compute);
        pass.Flags(RdgPassFlags::NeverCull);
        return pass;
    };
    add().Write(chain, RdgAccess::Uav, RdgLoad::Discard, {0, 1, 0, 1});
    add().Write(chain, RdgAccess::Uav, RdgLoad::Discard, {2, 1, 0, 1});
    add().Read(chain, RdgAccess::ShaderRead, {0, 1, 0, 1})
        .Write(chain, RdgAccess::Uav, RdgLoad::Discard, {1, 1, 0, 1});
    add().Read(chain, RdgAccess::ShaderRead, {1, nvrhi::TextureSubresourceSet::AllMipLevels, 0, 1});

    test.Compile();

    const std::vector<RdgDependency> expected{Edge(0, 2), Edge(1, 3), Edge(2, 3)};
    CHECK(test.result.dependencies == expected);
}
