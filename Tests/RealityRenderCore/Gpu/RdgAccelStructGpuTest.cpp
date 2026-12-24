// A TLAS built and traced by the passes of a render graph, with synchronization validation.
#include "../../RealityRHI/Gpu/RayTracingTestScene.h"
#include "../../RealityRHI/Gpu/ValidatedDevice.h"

#include <RealityRHI/RayTracing/BlasDesc.h>
#include <RealityRHI/RayTracing/BlasPool.h>
#include <RealityRHI/RayTracing/RayTracingSupport.h>
#include <RealityRHI/RayTracing/Tlas.h>
#include <RealityRenderCore/RDG/RdgCompileOptions.h>
#include <RealityRenderCore/RDG/RdgCompiledGraph.h>
#include <RealityRenderCore/RDG/RdgCompiler.h>
#include <RealityRenderCore/RDG/RdgExecutor.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderCore/RDG/RenderGraph.h>
#include <RealityRenderCore/Transient/TransientResourcePool.h>

#include <doctest/doctest.h>
#include <nvrhi/nvrhi.h>

#include <vector>

using namespace reality;
using namespace reality::rendercore;

TEST_CASE("The graph orders the build of a TLAS, its trace and the copy of the hits")
{
    RunValidated([](rhi::Device& device) {
        if (!rhi::RayTracingSupport::IsSupported(device.GetCaps()) ||
            !device.GetCaps().Has(rhi::DeviceFeature::RayQuery))
        {
            MESSAGE("SKIPPED: no ray queries on this device");
            return;
        }
        const std::unique_ptr<rhi::BlasPool> pool = rhi::BlasPool::Create(device);
        const std::unique_ptr<rhi::Tlas> tlas = rhi::Tlas::Create(device, "Test TLAS");
        REQUIRE(pool);
        REQUIRE(tlas);
        const RayTracingTestMesh mesh = CreateTestMesh(device, 0.0f, 32);
        rhi::BlasDesc desc;
        desc.geometries = {&mesh.geometry, 1};
        desc.debugName = "Test BLAS";
        const rhi::BlasId id = pool->Add(desc);
        REQUIRE(id != rhi::BlasId::Invalid);

        TestRayTracer tracer(device);
        rhi::BufferReadback readback(device);
        TransientResourcePool transients(device);
        RdgExecutor executor(device, transients, nullptr);
        RdgCompiler compiler;
        RdgCompiledGraph compiled;
        RenderGraph graph;
        std::vector<nvrhi::rt::IndirectInstanceDesc> instances;

        // One frame. It does not wait for the GPU.
        const auto frame = [&](bool build, bool copy) {
            REQUIRE(pool->Submit());
            graph.Reset();
            const RdgAccelStructId scene = graph.ImportAccelStruct("Scene", *tlas->Get());
            const RdgBufferId hits = graph.ImportBuffer("Hits", tracer.GetHits());
            if (build)
            {
                instances = {TestInstance(pool->GetAddress(id), 3, 5.0f)};
                graph.AddPass("BuildTlas", RdgPassKind::Compute)
                    .Write(scene)
                    .Flags(RdgPassFlags::AutomaticBarriers)
                    .Execute([&](const RdgPassContext& context) {
                        tlas->Build(context.GetCommandList(), instances);
                    });
            }
            graph.AddPass("Trace", RdgPassKind::Compute)
                .Read(scene)
                .Write(hits, RdgAccess::Uav, RdgLoad::Discard)
                .Execute([&, scene](const RdgPassContext& context) {
                    CHECK(&context.GetAccelStruct(scene) == tlas->Get());
                    tracer.Dispatch(context.GetCommandList(), context.GetAccelStruct(scene));
                });
            if (copy)
            {
                graph.AddPass("CopyHits", RdgPassKind::Copy)
                    .Read(hits, RdgAccess::CopyRead)
                    .Flags(RdgPassFlags::NeverCull)
                    .Execute([&](const RdgPassContext& context) {
                        REQUIRE(readback.Record(context.GetCommandList(), tracer.GetHits()));
                    });
            }
            compiler.Compile(graph, RdgCompileOptions{true, true}, compiled);
            const nvrhi::CommandListHandle commands = device.GetNvrhi().createCommandList();
            commands->open();
            REQUIRE(executor.Execute(graph, compiled, *commands));
            commands->close();
            device.GetNvrhi().executeCommandList(commands);
        };

        const RayHits expected{0, 4, 0, 0};
        // The first ones have compactions, and all of them are in flight together.
        for (int i = 0; i < 4; ++i)
        {
            frame(true, false);
        }
        frame(true, true);
        CHECK(ReadHits(device, readback) == expected);

        // Without building it again, the TLAS keeps what it had: no Submit has changed its BLAS since.
        REQUIRE(pool->Submit());
        readback.Reset();
        frame(false, true);
        CHECK(ReadHits(device, readback) == expected);
        CHECK(pool->GetStats().compactedCount == 1);
    });
}
