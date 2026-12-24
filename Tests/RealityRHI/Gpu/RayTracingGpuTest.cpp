// Acceleration structures on the GPU, with synchronization validation. They do nothing without ray tracing, and only
// trace with ray queries.
#include "RayTracingTestScene.h"
#include "ValidatedDevice.h"

#include <RealityRHI/RayTracing/BlasDesc.h>
#include <RealityRHI/RayTracing/BlasPool.h>
#include <RealityRHI/RayTracing/RayTracingSupport.h>
#include <RealityRHI/RayTracing/Tlas.h>

#include <doctest/doctest.h>
#include <nvrhi/nvrhi.h>

#include <optional>
#include <vector>

using namespace reality::rhi;

namespace
{

// Runs the test on a validated device with ray tracing, if it has it.
template <typename Test>
void RunWithRayTracing(Test&& test)
{
    RunValidated([&](Device& device) {
        if (!RayTracingSupport::IsSupported(device.GetCaps()))
        {
            MESSAGE("SKIPPED: no ray tracing on this device");
            return;
        }
        test(device);
    });
}

struct Scene
{
    explicit Scene(Device& usedDevice)
        : device(usedDevice)
        , pool(BlasPool::Create(usedDevice))
        , tlas(Tlas::Create(usedDevice, "Test TLAS"))
        , readback(usedDevice)
    {
        REQUIRE(pool);
        REQUIRE(tlas);
        if (usedDevice.GetCaps().Has(DeviceFeature::RayQuery))
        {
            tracer.emplace(usedDevice);
        }
        else
        {
            MESSAGE("No ray queries on this device: nothing is traced");
        }
    }

    BlasId Add(const RayTracingTestMesh& mesh, bool isUpdatable = false)
    {
        BlasDesc desc;
        desc.geometries = {&mesh.geometry, 1};
        desc.debugName = "Test BLAS";
        desc.isUpdatable = isUpdatable;
        const BlasId id = pool->Add(desc);
        REQUIRE(id != BlasId::Invalid);
        return id;
    }

    // One frame that builds the TLAS and traces it. Does not wait for the GPU. before: recorded first. Copies the
    // hits unless isRecorded.
    template <typename Before>
    void Frame(const std::vector<nvrhi::rt::IndirectInstanceDesc>& instances, Before&& before)
    {
        const nvrhi::CommandListHandle commands = device.GetNvrhi().createCommandList();
        commands->open();
        before(*commands);
        tlas->Build(*commands, instances);
        const bool isRead = tracer && !isRecorded;
        if (tracer)
        {
            tracer->Dispatch(*commands, *tlas->Get());
        }
        if (isRead)
        {
            REQUIRE(readback.Record(*commands, tracer->GetHits()));
            isRecorded = true;
        }
        commands->close();
        device.GetNvrhi().executeCommandList(commands);
    }

    void Frame(const std::vector<nvrhi::rt::IndirectInstanceDesc>& instances)
    {
        Frame(instances, [](nvrhi::ICommandList&) {});
    }

    // Traces a frame and checks what the rays hit.
    void Check(const std::vector<nvrhi::rt::IndirectInstanceDesc>& instances, const RayHits& expected)
    {
        Check(instances, expected, [](nvrhi::ICommandList&) {});
    }

    template <typename Before>
    void Check(const std::vector<nvrhi::rt::IndirectInstanceDesc>& instances, const RayHits& expected,
               Before&& before)
    {
        REQUIRE(device.WaitIdle());
        readback.Reset();
        isRecorded = false;
        Frame(instances, before);
        if (tracer)
        {
            CHECK(ReadHits(device, readback) == expected);
        }
    }

    // Some frames of compaction.
    void Settle()
    {
        for (int i = 0; i < 4; ++i)
        {
            REQUIRE(device.WaitIdle());
            REQUIRE(pool->Submit());
            device.GetNvrhi().runGarbageCollection();
        }
    }

    Device& device;
    std::unique_ptr<BlasPool> pool;
    std::unique_ptr<Tlas> tlas;
    BufferReadback readback;
    std::optional<TestRayTracer> tracer;
    bool isRecorded = false;
};

} // namespace

TEST_CASE("A static BLAS is built, compacted, and hit where it must be")
{
    RunWithRayTracing([](Device& device) {
        Scene scene(device);
        std::optional<RayTracingTestMesh> mesh = CreateTestMesh(device, 0.0f, 64);
        const BlasId id = scene.Add(*mesh);
        CHECK(scene.pool->GetAddress(id) == 0);
        CHECK(scene.pool->GetStats().count == 0);

        REQUIRE(scene.pool->Submit());
        const std::uint64_t builtAddress = scene.pool->GetAddress(id);
        CHECK(builtAddress != 0);
        CHECK(scene.pool->GetStats().count == 1);
        CHECK(scene.pool->GetStats().pendingCompactionCount == 1);
        // The pool keeps what the build reads.
        mesh.reset();
        device.GetNvrhi().runGarbageCollection();
        // Rays at x = 0 and 10 hit, those at 5 and 15 do not.
        const auto instances = [&] {
            return std::vector{TestInstance(scene.pool->GetAddress(id), 7),
                               TestInstance(scene.pool->GetAddress(id), 9, 10.0f)};
        };
        const RayHits expected{8, 0, 10, 0};
        scene.Check(instances(), expected);

        scene.Settle();
        const BlasPoolStats stats = scene.pool->GetStats();
        CHECK(stats.count == 1);
        CHECK(stats.pendingCompactionCount == 0);
        CHECK(stats.compactedCount == 1);
        CHECK(stats.byteSize < stats.uncompactedByteSize);
        CHECK(scene.pool->GetAddress(id) != builtAddress);
        MESSAGE("BLAS bytes: " << stats.uncompactedByteSize << " -> " << stats.byteSize);
        scene.Check(instances(), expected);
    });
}

TEST_CASE("Without r.RayTracing.BlasCompaction nothing is compacted")
{
    RunWithRayTracing([](Device& device) {
        const ScopedCVar compaction("r.RayTracing.BlasCompaction", false);
        Scene scene(device);
        const RayTracingTestMesh mesh = CreateTestMesh(device, 0.0f, 16);
        const BlasId id = scene.Add(mesh);
        REQUIRE(scene.pool->Submit());
        const std::uint64_t address = scene.pool->GetAddress(id);
        scene.Settle();
        CHECK(scene.pool->GetStats().compactedCount == 0);
        CHECK(scene.pool->GetStats().pendingCompactionCount == 0);
        CHECK(scene.pool->GetStats().byteSize == scene.pool->GetStats().uncompactedByteSize);
        CHECK(scene.pool->GetAddress(id) == address);
    });
}

TEST_CASE("Refit moves the triangles of an updatable BLAS without changing its address")
{
    RunWithRayTracing([](Device& device) {
        Scene scene(device);
        const RayTracingTestMesh mesh = CreateTestMesh(device, 0.0f);
        const RayTracingTestMesh moved = CreateTestMesh(device, 5.0f);
        const BlasId id = scene.Add(mesh, true);
        REQUIRE(scene.pool->Submit());
        const std::uint64_t address = scene.pool->GetAddress(id);
        const std::vector instances{TestInstance(address, 0)};
        scene.Check(instances, {1, 0, 0, 0});

        // Only the vertices change.
        nvrhi::rt::GeometryDesc geometry = mesh.geometry;
        geometry.geometryData.triangles.vertexBuffer = moved.vertices;
        const auto refit = [&](const nvrhi::rt::GeometryDesc& to) {
            return [&, to](nvrhi::ICommandList& commands) { scene.pool->Refit(commands, id, {&to, 1}); };
        };
        scene.Check(instances, {0, 1, 0, 0}, refit(geometry));

        // Several frames in flight, each with its refit.
        REQUIRE(device.WaitIdle());
        scene.readback.Reset();
        scene.isRecorded = true;
        for (int i = 0; i < 4; ++i)
        {
            scene.Frame(instances, refit(i % 2 == 0 ? mesh.geometry : geometry));
            REQUIRE(scene.pool->Submit());
        }
        scene.Check(instances, {1, 0, 0, 0}, refit(mesh.geometry));

        scene.Settle();
        CHECK(scene.pool->GetAddress(id) == address);
        CHECK(scene.pool->GetStats().compactedCount == 0);
    });
}

TEST_CASE("Releasing a BLAS with frames in flight that trace it is safe")
{
    RunWithRayTracing([](Device& device) {
        Scene scene(device);
        const RayTracingTestMesh first = CreateTestMesh(device, 0.0f, 32);
        const RayTracingTestMesh second = CreateTestMesh(device, 5.0f, 32);
        const BlasId a = scene.Add(first);
        const BlasId b = scene.Add(second);
        // Released before its build.
        scene.pool->Release(scene.Add(first));
        scene.pool->Release(BlasId::Invalid);
        REQUIRE(scene.pool->Submit());
        CHECK(scene.pool->GetStats().count == 2);

        scene.isRecorded = true; // Nothing is read back yet.
        const auto both = [&] {
            return std::vector{TestInstance(scene.pool->GetAddress(a), 0), TestInstance(scene.pool->GetAddress(b), 1)};
        };
        scene.Frame(both());
        REQUIRE(scene.pool->Submit()); // May compact, with the previous frame in flight.
        scene.Frame(both());
        scene.pool->Release(a);
        CHECK(scene.pool->GetAddress(a) == 0);
        CHECK(scene.pool->GetStats().count == 1);
        for (int i = 0; i < 4; ++i)
        {
            REQUIRE(scene.pool->Submit());
            scene.Frame({TestInstance(scene.pool->GetAddress(b), 1)});
            device.GetNvrhi().runGarbageCollection();
        }

        // Its place is taken by another one.
        const BlasId c = scene.Add(first);
        CHECK(c == a);
        REQUIRE(scene.pool->Submit());
        // Both squares again: the new one is where the released one was.
        scene.Check({TestInstance(scene.pool->GetAddress(c), 4), TestInstance(scene.pool->GetAddress(b), 1)},
                    {5, 2, 0, 0});
    });
}

TEST_CASE("A TLAS can be empty, grows, and can be built twice in one list")
{
    RunWithRayTracing([](Device& device) {
        Scene scene(device);
        scene.Check({}, {0, 0, 0, 0});

        const RayTracingTestMesh mesh = CreateTestMesh(device);
        const BlasId id = scene.Add(mesh);
        REQUIRE(scene.pool->Submit());
        const std::uint64_t address = scene.pool->GetAddress(id);

        nvrhi::rt::IAccelStruct* const small = scene.tlas->Get();
        REQUIRE(scene.tlas->Reserve(1));
        CHECK(scene.tlas->Get() == small);
        constexpr std::uint32_t kCount = 1000;
        REQUIRE(scene.tlas->Reserve(kCount));
        CHECK(scene.tlas->Get() != small);

        std::vector<nvrhi::rt::IndirectInstanceDesc> instances;
        for (std::uint32_t i = 0; i < kCount; ++i)
        {
            instances.push_back(TestInstance(address, i, 5.0f * static_cast<float>(i % 3)));
        }
        instances.resize(3);
        scene.Check(instances, {1, 2, 3, 0},
                    [&](nvrhi::ICommandList& commands) { scene.tlas->Build(commands, {}); });
        for (std::uint32_t i = 3; i < kCount; ++i)
        {
            instances.push_back(TestInstance(address, i, 1000.0f + 5.0f * static_cast<float>(i)));
        }
        scene.Check(instances, {1, 2, 3, 0});
        scene.Check({}, {0, 0, 0, 0});
    });
}

TEST_CASE("The builds and their barriers are valid without ray queries")
{
    // Vulkan limits the stages that may read acceleration structures without them.
    const ScopedCVar disabled("r.Device.DisabledFeatures", std::string("RayQuery"));
    RunWithRayTracing([](Device& device) {
        CHECK_FALSE(device.GetCaps().Has(DeviceFeature::RayQuery));
        Scene scene(device);
        const RayTracingTestMesh mesh = CreateTestMesh(device, 0.0f, 16);
        const BlasId id = scene.Add(mesh, true);
        REQUIRE(scene.pool->Submit());
        scene.Frame({TestInstance(scene.pool->GetAddress(id), 0)}, [&](nvrhi::ICommandList& commands) {
            scene.pool->Refit(commands, id, {&mesh.geometry, 1});
        });
    });
}

TEST_CASE("A BLAS that cannot be built is rejected")
{
    RunWithRayTracing([](Device& device) {
        Scene scene(device);
        const RayTracingTestMesh mesh = CreateTestMesh(device);
        CHECK(scene.pool->Add({}) == BlasId::Invalid);

        nvrhi::rt::GeometryDesc geometry = mesh.geometry;
        geometry.geometryData.triangles.indexCount = 4;
        BlasDesc desc;
        desc.geometries = {&geometry, 1};
        CHECK(scene.pool->Add(desc) == BlasId::Invalid);

        const nvrhi::BufferHandle plain = device.GetNvrhi().createBuffer(
            nvrhi::BufferDesc().setByteSize(64).setIsVertexBuffer(true).enableAutomaticStateTracking(
                nvrhi::ResourceStates::VertexBuffer));
        geometry = mesh.geometry;
        geometry.geometryData.triangles.vertexBuffer = plain;
        CHECK(scene.pool->Add(desc) == BlasId::Invalid);
        REQUIRE(scene.pool->Submit());
        CHECK(scene.pool->GetStats().count == 0);
    });
}
