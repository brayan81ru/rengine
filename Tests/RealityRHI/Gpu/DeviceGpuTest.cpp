#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityRHI/Device/Device.h>
#include <RealityRHI/Device/DeviceCaps.h>
#include <RealityRHI/Device/DeviceDesc.h>
#include <RealityRHI/Device/DeviceMessageCounters.h>
#include <RealityRHI/Platform/WindowSystem.h>

#include <doctest/doctest.h>
#include <nvrhi/nvrhi.h>

#include <array>
#include <cstdint>
#include <string>

using namespace reality;
using namespace reality::rhi;

namespace
{

// Sets a CVar as the command line would, for the duration of a test.
class ScopedCVar
{
public:
    ScopedCVar(const char* name, const core::CVarValue& value)
        : m_name(name)
    {
        REQUIRE(core::CVarRegistry::Get().Set(name, value, core::CVarLayer::CommandLine) ==
                core::CVarSetResult::Applied);
    }
    ~ScopedCVar() { core::CVarRegistry::Get().Clear(m_name, core::CVarLayer::CommandLine); }

    ScopedCVar(const ScopedCVar&) = delete;
    ScopedCVar& operator=(const ScopedCVar&) = delete;

private:
    const char* m_name;
};

// Submits an upload to every queue the device has.
void SubmitWork(Device& device)
{
    nvrhi::IDevice& nvrhiDevice = device.GetNvrhi();
    const std::array<std::uint32_t, 4> data{1, 2, 3, 4};

    const auto submit = [&](nvrhi::CommandQueue queue)
    {
        nvrhi::BufferHandle buffer = nvrhiDevice.createBuffer(
            nvrhi::BufferDesc()
                .setByteSize(sizeof(data))
                .setDebugName("Device test buffer")
                .enableAutomaticStateTracking(nvrhi::ResourceStates::Common));
        REQUIRE(buffer);
        nvrhi::CommandListHandle commands =
            nvrhiDevice.createCommandList(nvrhi::CommandListParameters().setQueueType(queue));
        REQUIRE(commands);
        commands->open();
        commands->writeBuffer(buffer, data.data(), sizeof(data));
        commands->close();
        nvrhiDevice.executeCommandList(commands, queue);
    };

    submit(nvrhi::CommandQueue::Graphics);
    if (device.GetCaps().Has(DeviceFeature::AsyncComputeQueue))
    {
        submit(nvrhi::CommandQueue::Compute);
    }
    if (device.GetCaps().Has(DeviceFeature::CopyQueue))
    {
        submit(nvrhi::CommandQueue::Copy);
    }
    CHECK(device.WaitIdle());
}

} // namespace

TEST_CASE("Every validation level starts, works and ends without errors")
{
    for (std::int32_t level = 0; level <= 3; ++level)
    {
        CAPTURE(level);
        const ScopedCVar validation("r.Device.Validation", level);
        DeviceMessageCounters counters;
        DeviceDesc desc;
        desc.messageCounters = &counters;
        {
            DeviceCreateStatus status = DeviceCreateStatus::Failed;
            auto device = Device::Create(desc, &status);
            REQUIRE(device);
            CHECK(status == DeviceCreateStatus::Success);
            CHECK(static_cast<std::int32_t>(device->GetValidationLevel()) == level);
            CHECK_FALSE(device->CanPresent());
            CHECK_FALSE(device->GetCaps().gpu.name.empty());
            CHECK(device->GetCaps().maxBindlessTextures > 0);
            CHECK(device->GetCaps().maxBindlessBuffers > 0);
            SubmitWork(*device);
        }
        CHECK(counters.errors == 0);
        MESSAGE("warnings: ", counters.warnings.load());
    }
}

TEST_CASE("A device that presents to the native window system has no errors")
{
    auto windows = WindowSystem::Create(WindowPlatform::Native);
    if (!windows)
    {
        MESSAGE("No display: presentation not tested");
        return;
    }

    const ScopedCVar validation("r.Device.Validation", std::int32_t{2});
    DeviceMessageCounters counters;
    DeviceDesc desc;
    desc.windowSystem = windows.get();
    desc.messageCounters = &counters;
    {
        auto device = Device::Create(desc);
        REQUIRE(device);
        CHECK(device->CanPresent());
        CHECK(device->GetValidationLevel() == ValidationLevel::Synchronization);
        SubmitWork(*device);
    }
    CHECK(counters.errors == 0);
}

TEST_CASE("Only one device at a time, and another one afterwards")
{
    auto first = Device::Create({});
    REQUIRE(first);

    DeviceCreateStatus status = DeviceCreateStatus::Success;
    CHECK(Device::Create({}, &status) == nullptr);
    CHECK(status == DeviceCreateStatus::Failed);
    // The rejected attempt must not break the first one.
    SubmitWork(*first);

    first.reset();
    CHECK(Device::Create({}) != nullptr);
}

TEST_CASE("Disabled features and an unknown GPU name fall back without errors")
{
    const ScopedCVar validation("r.Device.Validation", std::int32_t{2});
    const ScopedCVar gpu("r.Device.Gpu", std::string("no such GPU"));
    const ScopedCVar disabled("r.Device.DisabledFeatures",
                              std::string("AsyncComputeQueue, AccelerationStructure, MeshShader"));
    DeviceMessageCounters counters;
    DeviceDesc desc;
    desc.messageCounters = &counters;
    {
        auto device = Device::Create(desc);
        REQUIRE(device);
        CHECK_FALSE(device->GetCaps().Has(DeviceFeature::AsyncComputeQueue));
        CHECK_FALSE(device->GetCaps().Has(DeviceFeature::AccelerationStructure));
        CHECK_FALSE(device->GetCaps().Has(DeviceFeature::RayQuery));
        CHECK_FALSE(device->GetCaps().Has(DeviceFeature::RayTracingPipeline));
        CHECK_FALSE(device->GetCaps().Has(DeviceFeature::MeshShader));
        SubmitWork(*device);
    }
    CHECK(counters.errors == 0);
    CHECK(counters.warnings > 0);
}
