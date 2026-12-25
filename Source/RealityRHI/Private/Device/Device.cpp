#include <RealityRHI/Device/Device.h>

#include "Device/DeviceImpl.h"
#include "RhiLogCategories.h"

#include <RealityCore/Log/Log.h>
#include <RealityRHI/Device/DeviceDesc.h>

#include <exception>
#include <utility>

namespace reality::rhi
{

std::unique_ptr<Device> Device::Create(const DeviceDesc& desc, DeviceCreateStatus* status)
{
    DeviceCreateStatus result = DeviceCreateStatus::Failed;
    std::unique_ptr<Device> device;
    try
    {
        auto impl = std::make_unique<Impl>(desc.messageCounters);
        result = impl->Initialize(desc);
        if (result == DeviceCreateStatus::Success)
        {
            device = std::make_unique<Device>(std::move(impl));
        }
    }
    catch (const std::exception& error)
    {
        result = DeviceCreateStatus::Failed;
        REALITY_LOG(LogRHI, Error, "The device could not be created: {}", error.what());
    }

    if (status != nullptr)
    {
        *status = result;
    }
    return device;
}

Device::Device(std::unique_ptr<Impl> impl) noexcept
    : m_impl(std::move(impl))
{
}

Device::~Device() = default;

nvrhi::IDevice& Device::GetNvrhi() const noexcept
{
    return *m_impl->nvrhiDevice;
}

const DeviceCaps& Device::GetCaps() const noexcept
{
    return m_impl->caps;
}

bool Device::CanPresent() const noexcept
{
    return m_impl->canPresent;
}

ValidationLevel Device::GetValidationLevel() const noexcept
{
    return m_impl->instance.GetValidationLevel();
}

std::optional<GpuMemoryStats> Device::QueryMemory() const noexcept
{
    return m_impl->QueryMemory();
}

bool Device::WaitIdle()
{
    return m_impl->WaitIdle();
}

} // namespace reality::rhi
