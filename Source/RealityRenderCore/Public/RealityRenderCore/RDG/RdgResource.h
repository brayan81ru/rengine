#pragma once

#include <RealityRenderCore/RDG/RdgAccess.h>
#include <RealityRenderCore/RDG/RdgBufferDesc.h>
#include <RealityRenderCore/RDG/RdgExternalStates.h>
#include <RealityRenderCore/RDG/RdgResourceType.h>
#include <RealityRenderCore/RDG/RdgTextureDesc.h>

#include <nvrhi/nvrhi.h>

#include <cstdint>

namespace reality::rendercore
{

// A declared resource. Transient ones exist only as a description until the graph is executed; imported
// ones belong to someone else, who keeps them alive.
struct RdgResource
{
    const char* name = ""; // Static lifetime.
    RdgResourceType type = RdgResourceType::Texture;

    // The one of its type. In imported resources, copied from the description of NVRHI. Acceleration structures have none.
    RdgTextureDesc texture;
    RdgBufferDesc buffer;

    // All null in transient resources; otherwise, only the one of its type is not.
    nvrhi::ITexture* externalTexture = nullptr;
    nvrhi::IBuffer* externalBuffer = nullptr;
    nvrhi::rt::IAccelStruct* externalAccelStruct = nullptr;
    RdgExternalStates externalStates;

    // ToBit of every access declared by any pass, culled or not: this way the usage flags, and with them the
    // physical resource, do not change when a pass is culled.
    std::uint32_t accessMask = 0;

    bool IsImported() const noexcept
    {
        return externalTexture != nullptr || externalBuffer != nullptr || externalAccelStruct != nullptr;
    }
    bool HasAccess(RdgAccess access) const noexcept { return (accessMask & ToBit(access)) != 0; }
};

} // namespace reality::rendercore
