#include "Resources/GpuFactory.h"

#include "RendererLogCategories.h"

#include <RealityCore/Log/Log.h>
#include <RealityRHI/Device/Device.h>

#include <exception>
#include <string_view>

namespace reality::renderer
{
namespace
{

template <class Function>
auto Guarded(std::string_view what, std::string_view name, Function&& create) noexcept -> decltype(create())
{
    try
    {
        auto handle = create();
        if (!handle)
        {
            REALITY_LOG(LogRenderer, Error, "Creating the {} '{}' failed", what, name);
        }
        return handle;
    }
    catch (const std::exception& error)
    {
        REALITY_LOG(LogRenderer, Error, "Creating the {} '{}' failed: {}", what, name, error.what());
        return nullptr;
    }
}

} // namespace

nvrhi::BufferHandle GpuFactory::CreateBuffer(rhi::Device& device, const nvrhi::BufferDesc& desc) noexcept
{
    return Guarded("buffer", desc.debugName, [&] { return device.GetNvrhi().createBuffer(desc); });
}

nvrhi::TextureHandle GpuFactory::CreateTexture(rhi::Device& device, const nvrhi::TextureDesc& desc) noexcept
{
    return Guarded("texture", desc.debugName, [&] { return device.GetNvrhi().createTexture(desc); });
}

nvrhi::BindingLayoutHandle GpuFactory::CreateLayout(rhi::Device& device, nvrhi::BindingLayoutDesc desc) noexcept
{
    desc.bindingOffsets.shaderResource = 0;
    desc.bindingOffsets.sampler = 0;
    desc.bindingOffsets.constantBuffer = 0;
    desc.bindingOffsets.unorderedAccess = 0;
    return Guarded("binding layout", "", [&] { return device.GetNvrhi().createBindingLayout(desc); });
}

nvrhi::BindingSetHandle GpuFactory::CreateSet(rhi::Device& device, const nvrhi::BindingSetDesc& desc,
                                              nvrhi::IBindingLayout& layout) noexcept
{
    return Guarded("binding set", "", [&] { return device.GetNvrhi().createBindingSet(desc, &layout); });
}

} // namespace reality::renderer
