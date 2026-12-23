#pragma once

#include <nvrhi/nvrhi.h>

#include <cstdint>

namespace reality::renderer
{

struct RendererContext;

// Creates the large textures of the shadows without asking the device for more than it can give at once,
// rhi::DeviceCaps::maxMemoryAllocationSize, which is an error of the validation layers and may lose the device. NVRHI gives each
// texture its own allocation, so the limit is for each texture and not for all of them.
//
// Ownership: whoever calls. Threads: the Render Thread.
class ShadowTextureFactory
{
public:
    ShadowTextureFactory() = delete;

    // What the driver needs for that texture, with its padding and its metadata. It creates it with TextureDesc::isVirtual,
    // which takes no memory, asks with IDevice::getTextureMemoryRequirements and releases it. 0 if it could not.
    static std::uint64_t GetByteSize(const RendererContext& context, const nvrhi::TextureDesc& desc);

    // desc.width and height, equal, are halved while the texture is over maxBytes, down to minSide. The texture has the
    // side that was used in its description. nullptr, with the reason logged, if not even that one could be created. A side that
    // is not the one of desc is logged as a warning: the caller has to call it only when something changes.
    // maxBytes: 0, no limit. Without it, the one of the device.
    static nvrhi::TextureHandle CreateSquare(const RendererContext& context, nvrhi::TextureDesc desc, std::uint32_t minSide,
                                             std::uint64_t maxBytes);
    static nvrhi::TextureHandle CreateSquare(const RendererContext& context, const nvrhi::TextureDesc& desc,
                                             std::uint32_t minSide);
};

} // namespace reality::renderer
