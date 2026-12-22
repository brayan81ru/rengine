#pragma once

namespace reality::rhi
{

class WindowSystem;
struct DeviceMessageCounters;

// What the application needs from a Device. What the user chooses comes from CVars, see Device.
struct DeviceDesc
{
    // The device will be able to present to windows of this system, which must outlive it. nullptr or
    // a Headless system: the device renders, but cannot have a swapchain.
    WindowSystem* windowSystem = nullptr;

    // Optional. Must outlive the device.
    DeviceMessageCounters* messageCounters = nullptr;
};

} // namespace reality::rhi
