#pragma once

#include <RealityRHI/Device/DeviceCreateStatus.h>
#include <RealityRHI/Device/GpuMemoryStats.h>
#include <RealityRHI/Device/ValidationLevel.h>

#include <memory>
#include <optional>

namespace nvrhi
{
class IDevice;
}

namespace reality::rhi
{

struct DeviceCaps;
struct DeviceDesc;

// The GPU, through NVRHI on Vulkan 1.3: instance, chosen GPU, queues and validation. Vulkan itself is
// not exposed outside RealityRHI.
//
// CVars, read once by Create. All of them are StartupOnly:
// - r.Device.Gpu: part of the name of the GPU to use, ignoring ASCII case. Empty, or without a
//   compatible match (warning): the best one, see GpuSelector.
// - r.Device.Validation: a ValidationLevel as an integer, clamped to the valid range. Defaults to
//   Synchronization in debug builds and Off in the others. DevelopmentOnly.
// - r.Device.DisabledFeatures: optional features to ignore, see DeviceFeatureSet::Parse. For trying
//   the fallbacks on a GPU that does not need them.
//
// Ownership: the application owns it and passes it by reference. At most one may exist at a time,
// because the table of Vulkan functions shared with NVRHI is global; another may be created later.
// Lifetime: the WindowSystem and the counters of its DeviceDesc must outlive it. It must outlive
// everything created from it: NVRHI handles, surfaces and swapchains.
// Threads: created and destroyed on the main thread. The const functions are safe from any thread.
// GetNvrhi has the rules of NVRHI: creating resources and recording different command lists are safe
// from any thread; submitting, presenting, WaitIdle and collecting garbage belong to one thread at a
// time: the Render Thread, where there is one.
class Device
{
public:
    // Defined in a private header, for the rest of RealityRHI.
    struct Impl;

    // nullptr, with the reason logged, if there is no usable device; status then tells which kind of
    // reason, for a message to the user. Never throws because of Vulkan or NVRHI. Logs the GPU and
    // its capabilities.
    //
    // Missing validation layers are not an error: they are logged as a warning and GetValidationLevel
    // returns the level in effect.
    static std::unique_ptr<Device> Create(const DeviceDesc& desc, DeviceCreateStatus* status = nullptr);

    // Only RealityRHI can call it. Use Create.
    explicit Device(std::unique_ptr<Impl> impl) noexcept;

    // Waits for the GPU. Every other thread must have stopped using the device.
    ~Device();

    Device(const Device&) = delete;
    Device& operator=(const Device&) = delete;

    // To create resources and submit work. Includes the validation layer of NVRHI if it is active.
    // Ask GetCaps, not queryFeatureSupport, for optional features. In particular, a command
    // queue without its feature must not be used at all.
    nvrhi::IDevice& GetNvrhi() const noexcept;

    const DeviceCaps& GetCaps() const noexcept;

    // Whether it can have swapchains.
    bool CanPresent() const noexcept;

    ValidationLevel GetValidationLevel() const noexcept;

    // Asks the driver: not for every frame. Empty if the GPU does not have VK_EXT_memory_budget, which is optional: some
    // drivers and MoltenVK versions lack it.
    std::optional<GpuMemoryStats> QueryMemory() const noexcept;

    // Blocks until every queue has finished. Not for every frame. false, with the reason logged, if
    // the device was lost: it must then be destroyed and created again. On success, the event queries of
    // the work already submitted are complete.
    bool WaitIdle();

    Impl& GetImpl() noexcept { return *m_impl; }

private:
    std::unique_ptr<Impl> m_impl;
};

} // namespace reality::rhi
