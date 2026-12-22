#include <RealityRHI/Swapchain/Swapchain.h>

#include "RhiLogCategories.h"
#include "Swapchain/SwapchainImpl.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Log/Log.h>

#include <exception>
#include <utility>

namespace reality::rhi
{

std::unique_ptr<Swapchain> Swapchain::Create(Device& device, Window& window)
{
    try
    {
        auto impl = std::make_unique<Impl>(device);
        if (!impl->Initialize(window))
        {
            return nullptr;
        }
        return std::make_unique<Swapchain>(std::move(impl));
    }
    catch (const std::exception& error)
    {
        REALITY_LOG(LogRHI, Error, "The swapchain could not be created: {}", error.what());
        return nullptr;
    }
}

Swapchain::Swapchain(std::unique_ptr<Impl> impl) noexcept
    : m_impl(std::move(impl))
{
}

Swapchain::~Swapchain() = default;

SwapchainStatus Swapchain::BeginFrame(Extent2D framebufferSize)
{
    return m_impl->BeginFrame(framebufferSize);
}

SwapchainStatus Swapchain::Present()
{
    return m_impl->Present();
}

nvrhi::ITexture* Swapchain::GetBackBuffer() const noexcept
{
    REALITY_ASSERT_MSG(m_impl->hasBackBuffer, "There is no back buffer outside of a frame");
    return m_impl->hasBackBuffer ? m_impl->swapchain->GetBackBuffer() : nullptr;
}

nvrhi::Format Swapchain::GetFormat() const noexcept
{
    return m_impl->format.format;
}

Extent2D Swapchain::GetExtent() const noexcept
{
    return m_impl->backBufferExtent;
}

std::uint64_t Swapchain::GetGeneration() const noexcept
{
    return m_impl->generation;
}

} // namespace reality::rhi
