#include "Shadows/ShadowTextureFactory.h"

#include "RendererContext.h"
#include "RendererLogCategories.h"
#include "Resources/GpuFactory.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Log/Log.h>
#include <RealityRHI/Device/Device.h>
#include <RealityRHI/Device/DeviceCaps.h>

namespace reality::renderer
{

std::uint64_t ShadowTextureFactory::GetByteSize(const RendererContext& context, const nvrhi::TextureDesc& desc)
{
    nvrhi::TextureDesc virtualDesc = desc;
    virtualDesc.isVirtual = true;
    // Nobody uses it: it has no memory, and so no state.
    virtualDesc.initialState = nvrhi::ResourceStates::Unknown;
    virtualDesc.keepInitialState = false;
    const nvrhi::TextureHandle texture = GpuFactory::CreateTexture(context.device, virtualDesc);
    return texture ? context.device.GetNvrhi().getTextureMemoryRequirements(texture).size : 0;
}

nvrhi::TextureHandle ShadowTextureFactory::CreateSquare(const RendererContext& context, nvrhi::TextureDesc desc,
                                                        std::uint32_t minSide, std::uint64_t maxBytes)
{
    REALITY_ASSERT(desc.width == desc.height && desc.width >= minSide && minSide > 0);
    const std::uint32_t asked = desc.width;
    while (maxBytes != 0 && desc.width / 2 >= minSide && GetByteSize(context, desc) > maxBytes)
    {
        desc.width /= 2;
        desc.height = desc.width;
    }
    if (desc.width != asked)
    {
        REALITY_LOG(LogRenderer, Warning,
                    "{}: {} slices of {} texels are more than what the GPU can allocate at once, {} MiB. They have {}",
                    desc.debugName, desc.arraySize, asked, maxBytes >> 20, desc.width);
    }
    return GpuFactory::CreateTexture(context.device, desc);
}

nvrhi::TextureHandle ShadowTextureFactory::CreateSquare(const RendererContext& context, const nvrhi::TextureDesc& desc,
                                                        std::uint32_t minSide)
{
    return CreateSquare(context, desc, minSide, context.device.GetCaps().maxMemoryAllocationSize);
}

} // namespace reality::renderer
