#pragma once

#include <RealityRenderCore/RDG/RdgBufferDesc.h>
#include <RealityRenderCore/RDG/RdgResourceType.h>
#include <RealityRenderCore/RDG/RdgTextureDesc.h>

#include <cstdint>

namespace reality::rendercore
{

struct RdgResource;

// Everything that decides the description of a physical resource: equal keys can use the same one.
struct TransientKey
{
    // What, besides its description, the accesses of a resource ask of the physical one.
    enum Usage : std::uint8_t
    {
        kUav = 1 << 0,
        kRenderTarget = 1 << 1,
        kShaderResource = 1 << 2,
        kVertexBuffer = 1 << 3,
        kIndexBuffer = 1 << 4,
        kConstantBuffer = 1 << 5,
        kIndirectBuffer = 1 << 6
    };

    RdgResourceType type = RdgResourceType::Texture;
    RdgTextureDesc texture; // Default in buffers.
    RdgBufferDesc buffer;   // Default in textures.
    std::uint8_t usage = 0;

    static TransientKey From(const RdgResource& resource);

    bool operator==(const TransientKey&) const = default;
};

} // namespace reality::rendercore
