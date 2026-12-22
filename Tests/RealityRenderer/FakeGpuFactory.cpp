// GpuFactory without a GPU, for the tests of what creates resources: it replaces, when the test is linked, every
// function of the one of the library, which the GPU tests use. Only buffers exist.
#include "FakeBuffer.h"
#include "Resources/GpuFactory.h"

namespace reality::renderer
{

nvrhi::BufferHandle GpuFactory::CreateBuffer(rhi::Device&, const nvrhi::BufferDesc& desc) noexcept
{
    return nvrhi::BufferHandle::Create(new FakeBuffer(desc));
}

nvrhi::TextureHandle GpuFactory::CreateTexture(rhi::Device&, const nvrhi::TextureDesc&) noexcept
{
    return nullptr;
}

nvrhi::BindingLayoutHandle GpuFactory::CreateLayout(rhi::Device&, nvrhi::BindingLayoutDesc) noexcept
{
    return nullptr;
}

nvrhi::BindingSetHandle GpuFactory::CreateSet(rhi::Device&, const nvrhi::BindingSetDesc&,
                                              nvrhi::IBindingLayout&) noexcept
{
    return nullptr;
}

} // namespace reality::renderer
