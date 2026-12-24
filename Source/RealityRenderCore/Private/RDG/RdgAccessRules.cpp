#include <RealityRenderCore/RDG/RdgAccessRules.h>

#include <bit>
#include <cstdint>

namespace reality::rendercore
{

namespace
{

using nvrhi::ResourceStates;

constexpr std::uint32_t Bits(ResourceStates states) noexcept
{
    return static_cast<std::uint32_t>(states);
}

constexpr std::uint32_t kWriteStates =
    Bits(ResourceStates::UnorderedAccess) | Bits(ResourceStates::RenderTarget) |
    Bits(ResourceStates::DepthWrite) | Bits(ResourceStates::StreamOut) | Bits(ResourceStates::CopyDest) |
    Bits(ResourceStates::ResolveDest) | Bits(ResourceStates::AccelStructWrite) |
    Bits(ResourceStates::OpacityMicromapWrite) | Bits(ResourceStates::ConvertCoopVecMatrixOutput);

// Classes of the Vulkan image layouts of g_ResourceStateMap of NVRHI, one bit each.
constexpr std::uint32_t kShaderReadLayout = 1;
constexpr std::uint32_t kDepthReadLayout = 2;

std::uint32_t LayoutsOf(std::uint32_t states) noexcept
{
    constexpr std::uint32_t shaderRead = Bits(ResourceStates::ShaderResource);
    constexpr std::uint32_t depthRead = Bits(ResourceStates::DepthRead);
    constexpr std::uint32_t transferSource =
        Bits(ResourceStates::CopySource) | Bits(ResourceStates::ResolveSource);
    constexpr std::uint32_t present = Bits(ResourceStates::Present);
    constexpr std::uint32_t shadingRate = Bits(ResourceStates::ShadingRateSurface);

    std::uint32_t layouts = 0;
    layouts |= (states & shaderRead) != 0 ? kShaderReadLayout : 0u;
    layouts |= (states & depthRead) != 0 ? kDepthReadLayout : 0u;
    layouts |= (states & transferSource) != 0 ? 4u : 0u;
    layouts |= (states & present) != 0 ? 8u : 0u;
    layouts |= (states & shadingRate) != 0 ? 16u : 0u;
    layouts |= (states & ~(shaderRead | depthRead | transferSource | present | shadingRate)) != 0 ? 32u : 0u;
    return layouts;
}

} // namespace

nvrhi::ResourceStates RdgAccessRules::ToStates(RdgAccess access, nvrhi::Format format) noexcept
{
    bool isDepth = false;
    if (format != nvrhi::Format::UNKNOWN)
    {
        const nvrhi::FormatInfo& info = nvrhi::getFormatInfo(format);
        isDepth = info.hasDepth || info.hasStencil;
    }
    const auto shaderRead = [isDepth](ResourceStates states) {
        return isDepth ? states | ResourceStates::DepthRead : states;
    };

    switch (access)
    {
    case RdgAccess::ShaderRead:
        return shaderRead(ResourceStates::ShaderResource);
    case RdgAccess::PixelShaderRead:
        return shaderRead(ResourceStates::PixelShaderResource);
    case RdgAccess::NonPixelShaderRead:
        return shaderRead(ResourceStates::NonPixelShaderResource);
    case RdgAccess::ConstantRead:
        return ResourceStates::ConstantBuffer;
    case RdgAccess::VertexRead:
        return ResourceStates::VertexBuffer;
    case RdgAccess::IndexRead:
        return ResourceStates::IndexBuffer;
    case RdgAccess::IndirectRead:
        return ResourceStates::IndirectArgument;
    case RdgAccess::CopyRead:
        return ResourceStates::CopySource;
    case RdgAccess::ResolveRead:
        return ResourceStates::ResolveSource;
    case RdgAccess::Uav:
        return ResourceStates::UnorderedAccess;
    case RdgAccess::CopyWrite:
        return ResourceStates::CopyDest;
    case RdgAccess::ResolveWrite:
        return ResourceStates::ResolveDest;
    case RdgAccess::ColorWrite:
        return ResourceStates::RenderTarget;
    case RdgAccess::DepthWrite:
        return ResourceStates::DepthWrite;
    case RdgAccess::DepthRead:
        return ResourceStates::DepthRead;
    case RdgAccess::AccelStructRead:
        return ResourceStates::AccelStructRead;
    case RdgAccess::AccelStructWrite:
        return ResourceStates::AccelStructWrite;
    case RdgAccess::Count:
        break;
    }
    return ResourceStates::Unknown;
}

bool RdgAccessRules::CanCombine(nvrhi::ResourceStates a, nvrhi::ResourceStates b, bool isTexture) noexcept
{
    if (a == ResourceStates::Unknown || b == ResourceStates::Unknown || ((Bits(a) | Bits(b)) & kWriteStates) != 0)
    {
        return false;
    }
    if (!isTexture)
    {
        return true;
    }
    const std::uint32_t layouts = LayoutsOf(Bits(a)) | LayoutsOf(Bits(b));
    return std::has_single_bit(layouts) || layouts == (kShaderReadLayout | kDepthReadLayout);
}

} // namespace reality::rendercore
