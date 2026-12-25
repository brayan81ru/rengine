#include "Resources/BindingLayoutCache.h"

#include "RendererContext.h"
#include "Resources/GpuFactory.h"

namespace reality::renderer
{

BindingLayoutCache::BindingLayoutCache(rhi::Device& device) noexcept
    : m_device(device)
{
}

nvrhi::BindingLayoutHandle BindingLayoutCache::Get(const nvrhi::BindingLayoutDesc& desc)
{
    for (const Entry& entry : m_entries)
    {
        if (entry.desc.visibility == desc.visibility && entry.desc.registerSpace == desc.registerSpace
            && entry.desc.registerSpaceIsDescriptorSet == desc.registerSpaceIsDescriptorSet
            && entry.desc.bindings == desc.bindings)
        {
            return entry.layout;
        }
    }
    nvrhi::BindingLayoutHandle layout = GpuFactory::CreateLayout(m_device, desc);
    if (layout)
    {
        m_entries.push_back({desc, layout});
    }
    return layout;
}

nvrhi::BindingLayoutHandle BindingLayoutCache::GetOrCreate(const RendererContext& context,
                                                           const nvrhi::BindingLayoutDesc& desc)
{
    return context.layouts != nullptr ? context.layouts->Get(desc) : GpuFactory::CreateLayout(context.device, desc);
}

} // namespace reality::renderer
