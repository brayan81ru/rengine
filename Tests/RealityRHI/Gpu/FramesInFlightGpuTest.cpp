#include "ScopedCVar.h"

#include <RealityRHI/Device/Device.h>
#include <RealityRHI/Device/DeviceDesc.h>
#include <RealityRHI/Device/DeviceMessageCounters.h>
#include <RealityRHI/Swapchain/FramesInFlight.h>

#include <doctest/doctest.h>
#include <nvrhi/nvrhi.h>

#include <array>
#include <cstdint>
#include <vector>

using namespace reality::rhi;

TEST_CASE("Frames in flight: slots are free again when they come back, also when the count changes")
{
    const ScopedCVar validation("r.Device.Validation", std::int32_t{2});
    ScopedCVar framesInFlight("r.FramesInFlight", std::int32_t{2});
    DeviceMessageCounters counters;
    DeviceDesc desc;
    desc.messageCounters = &counters;
    {
        const auto device = Device::Create(desc);
        REQUIRE(device);
        CHECK(device->GetValidationLevel() == ValidationLevel::Synchronization);
        nvrhi::IDevice& nvrhiDevice = device->GetNvrhi();

        FramesInFlight frames(*device);
        CHECK(frames.GetFrameNumber() == 0);

        const std::vector<std::uint8_t> data(1 << 20, std::uint8_t{7});
        const nvrhi::BufferHandle buffer = nvrhiDevice.createBuffer(
            nvrhi::BufferDesc()
                .setByteSize(data.size())
                .setDebugName("Frames test buffer")
                .enableAutomaticStateTracking(nvrhi::ResourceStates::Common));
        const nvrhi::CommandListHandle commands = nvrhiDevice.createCommandList();
        std::array<nvrhi::EventQueryHandle, FramesInFlight::kMaxCount> submitted;
        for (nvrhi::EventQueryHandle& query : submitted)
        {
            query = nvrhiDevice.createEventQuery();
        }

        // The CVar and the count it means after clamping.
        constexpr std::array<std::array<std::int32_t, 2>, 6> kSteps{
            {{2, 2}, {3, 3}, {1, 1}, {0, 1}, {99, 3}, {2, 2}}};
        std::uint64_t frameNumber = 0;
        for (const auto& [value, count] : kSteps)
        {
            CAPTURE(value);
            framesInFlight.Set(std::int32_t{value});
            std::array<bool, FramesInFlight::kMaxCount> isSet{};
            for (int frame = 0; frame < 12; ++frame)
            {
                REQUIRE(frames.Begin());
                CHECK(frames.GetFrameNumber() == ++frameNumber);
                const std::uint32_t slot = frames.GetSlot();
                CHECK(slot == (frameNumber - 1) % static_cast<std::uint32_t>(count));
                if (isSet[slot])
                {
                    CHECK(nvrhiDevice.pollEventQuery(submitted[slot]));
                }
                // Some frames submit nothing.
                if (frame % 5 != 4)
                {
                    commands->open();
                    commands->writeBuffer(buffer, data.data(), data.size());
                    commands->close();
                    nvrhiDevice.executeCommandList(commands);
                }
                nvrhiDevice.resetEventQuery(submitted[slot]);
                nvrhiDevice.setEventQuery(submitted[slot], nvrhi::CommandQueue::Graphics);
                isSet[slot] = true;
                frames.End();
            }
        }
        CHECK(device->WaitIdle());
    }
    CHECK(counters.errors == 0);
}
