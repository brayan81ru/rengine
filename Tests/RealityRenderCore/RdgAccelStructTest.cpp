#include "CompiledTestGraph.h"
#include "FakeAccelStruct.h"
#include "FakeBuffer.h"
#include "../RealityCore/ScopedAssertRecorder.h"

#include <doctest/doctest.h>

using namespace reality::rendercore;
using States = nvrhi::ResourceStates;

namespace
{

RdgPassBuilder AddKept(CompiledTestGraph& test)
{
    auto pass = test.graph.AddPass("Pass", RdgPassKind::Compute);
    pass.Flags(RdgPassFlags::NeverCull);
    return pass;
}

} // namespace

TEST_CASE("The pass that builds a TLAS is not culled, even if nobody reads it")
{
    FakeAccelStruct accelStruct;
    CompiledTestGraph test;
    const RdgAccelStructId id = test.graph.ImportAccelStruct("TLAS", accelStruct);
    auto build = test.graph.AddPass("Build", RdgPassKind::Compute);
    build.Write(id).Flags(RdgPassFlags::AutomaticBarriers);

    test.Compile();

    CHECK(test.Runs(build));
    CHECK(test.result.culledPassCount == 0);
    REQUIRE(test.TransitionsOf(0).size() == 1);
    CHECK(test.TransitionsOf(0)[0].before == States::AccelStructRead);
    CHECK(test.TransitionsOf(0)[0].after == States::AccelStructWrite);
}

TEST_CASE("A TLAS goes to the read state for the passes that trace it")
{
    FakeAccelStruct accelStruct;
    CompiledTestGraph test;
    const RdgAccelStructId id = test.graph.ImportAccelStruct("TLAS", accelStruct);
    auto build = AddKept(test);
    build.Write(id);
    auto first = AddKept(test);
    first.Read(id);
    auto second = AddKept(test);
    second.Read(id);

    test.Compile();

    REQUIRE(test.TransitionsOf(1).size() == 1);
    CHECK(test.TransitionsOf(1)[0].before == States::AccelStructWrite);
    CHECK(test.TransitionsOf(1)[0].after == States::AccelStructRead);
    CHECK(test.TransitionsOf(2).empty());
    CHECK_FALSE(test.result.groups[1].needsFullBarrier);
    REQUIRE(test.result.dependencies.size() == 2);
    CHECK(test.result.dependencies[0].before == build.GetId());
    CHECK(test.result.dependencies[0].after == first.GetId());
    CHECK(test.result.dependencies[1].after == second.GetId());
}

TEST_CASE("The state of a TLAS built with automatic barriers is left to NVRHI")
{
    FakeAccelStruct accelStruct;
    CompiledTestGraph test;
    const RdgAccelStructId id = test.graph.ImportAccelStruct("TLAS", accelStruct);
    AddKept(test).Write(id).Flags(RdgPassFlags::AutomaticBarriers);
    AddKept(test).Read(id);

    test.Compile();

    REQUIRE(test.TransitionsOf(1).size() == 1);
    CHECK(test.TransitionsOf(1)[0].before == States::Unknown);
    CHECK(test.TransitionsOf(1)[0].after == States::AccelStructRead);
}

TEST_CASE("A TLAS that was not built in the graph can be traced")
{
    FakeAccelStruct accelStruct;
    CompiledTestGraph test;
    const RdgAccelStructId id = test.graph.ImportAccelStruct("TLAS", accelStruct);
    auto trace = AddKept(test);
    trace.Read(id);
    const ScopedAssertRecorder asserts;

    test.Compile();

    CHECK(test.Runs(trace));
    CHECK(asserts.GetCount() == 0);
}

TEST_CASE("Acceleration structures only take their own accesses, in compute passes")
{
    FakeAccelStruct accelStruct;
    FakeBuffer buffer;
    CompiledTestGraph test;
    const RdgAccelStructId id = test.graph.ImportAccelStruct("TLAS", accelStruct);
    const RdgBufferId bufferId = test.graph.ImportBuffer("Buffer", buffer);
    const ScopedAssertRecorder asserts;

    test.graph.AddPass("Raster", RdgPassKind::Raster).Read(id);
    test.graph.AddPass("Copy", RdgPassKind::Copy).Write(id);
    CHECK(asserts.GetCount() == 2);
    test.graph.AddPass("Buffer", RdgPassKind::Compute).Read(bufferId, RdgAccess::AccelStructRead);
    CHECK(asserts.GetCount() == 3);
    // Built and traced by the same pass.
    test.graph.AddPass("Both", RdgPassKind::Compute).Write(id).Read(id);
    CHECK(asserts.GetCount() == 4);
}
