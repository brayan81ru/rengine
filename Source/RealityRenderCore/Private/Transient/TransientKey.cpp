#include "TransientKey.h"

#include <RealityRenderCore/RDG/RdgResource.h>

#include <cstdint>

namespace reality::rendercore
{

TransientKey TransientKey::From(const RdgResource& resource)
{
    TransientKey key;
    key.type = resource.type;
    const auto add = [&](bool condition, Usage bit) {
        key.usage = static_cast<std::uint8_t>(key.usage | (condition ? bit : 0));
    };
    add(resource.HasAccess(RdgAccess::Uav), kUav);
    if (resource.type == RdgResourceType::Texture)
    {
        key.texture = resource.texture;
        add(resource.HasAccess(RdgAccess::ColorWrite) || resource.HasAccess(RdgAccess::DepthWrite) ||
                resource.HasAccess(RdgAccess::DepthRead),
            kRenderTarget);
        add(resource.HasAccess(RdgAccess::ShaderRead) || resource.HasAccess(RdgAccess::PixelShaderRead) ||
                resource.HasAccess(RdgAccess::NonPixelShaderRead),
            kShaderResource);
    }
    else
    {
        key.buffer = resource.buffer;
        add(resource.HasAccess(RdgAccess::VertexRead), kVertexBuffer);
        add(resource.HasAccess(RdgAccess::IndexRead), kIndexBuffer);
        add(resource.HasAccess(RdgAccess::ConstantRead), kConstantBuffer);
        add(resource.HasAccess(RdgAccess::IndirectRead), kIndirectBuffer);
    }
    return key;
}

} // namespace reality::rendercore
