#pragma once

#include <nvrhi/nvrhi.h>

namespace reality::rhi
{
class Device;
}

namespace reality::renderer
{

// Creates resources of NVRHI. If one could not be created, the reason is logged and the result is null: nothing throws.
//
// Ownership: whoever calls. Threads: safe from any thread, as NVRHI.
class GpuFactory
{
public:
    GpuFactory() = delete;

    static nvrhi::BufferHandle CreateBuffer(rhi::Device& device, const nvrhi::BufferDesc& desc) noexcept;
    static nvrhi::TextureHandle CreateTexture(rhi::Device& device, const nvrhi::TextureDesc& desc) noexcept;

    // The one of the shaders of the engine: every binding offset is 0, so a slot is the binding of the shader.
    static nvrhi::BindingLayoutHandle CreateLayout(rhi::Device& device, nvrhi::BindingLayoutDesc desc) noexcept;
    static nvrhi::BindingSetHandle CreateSet(rhi::Device& device, const nvrhi::BindingSetDesc& desc,
                                             nvrhi::IBindingLayout& layout) noexcept;
};

} // namespace reality::renderer
