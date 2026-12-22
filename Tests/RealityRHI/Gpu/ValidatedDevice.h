#pragma once

#include "ScopedCVar.h"

#include <RealityRHI/Device/Device.h>
#include <RealityRHI/Device/DeviceDesc.h>
#include <RealityRHI/Device/DeviceMessageCounters.h>

#include <doctest/doctest.h>

#include <cstdint>
#include <memory>

// Runs a test on a device with synchronization validation, and requires no errors, also from its
// destruction.
template <typename Test>
void RunValidated(Test&& test)
{
    using namespace reality::rhi;
    const ScopedCVar validation("r.Device.Validation", std::int32_t{2});
    DeviceMessageCounters counters;
    DeviceDesc desc;
    desc.messageCounters = &counters;
    {
        const std::unique_ptr<Device> device = Device::Create(desc);
        REQUIRE(device);
        CHECK(device->GetValidationLevel() == ValidationLevel::Synchronization);
        test(*device);
        CHECK(device->WaitIdle());
    }
    CHECK(counters.errors == 0);
}
