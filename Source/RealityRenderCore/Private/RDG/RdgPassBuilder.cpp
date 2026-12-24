#include <RealityRenderCore/RDG/RdgPassBuilder.h>

#include "RdgSubresources.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityRenderCore/RDG/RdgAccessRules.h>
#include <RealityRenderCore/RDG/RenderGraph.h>

#include <algorithm>
#include <cstdint>

// Mistakes are asserted and the declaration that has them is ignored, so that the graph stays valid.
namespace reality::rendercore
{

namespace
{

bool Check(bool condition) noexcept
{
    REALITY_ASSERT(condition);
    return condition;
}

bool IsTextureOnly(RdgAccess access) noexcept
{
    return access == RdgAccess::ResolveRead || access == RdgAccess::ResolveWrite ||
           access == RdgAccess::ColorWrite || access == RdgAccess::DepthWrite || access == RdgAccess::DepthRead;
}

bool IsBufferOnly(RdgAccess access) noexcept
{
    return access == RdgAccess::ConstantRead || access == RdgAccess::VertexRead ||
           access == RdgAccess::IndexRead || access == RdgAccess::IndirectRead;
}

bool IsAccelStructOnly(RdgAccess access) noexcept
{
    return access == RdgAccess::AccelStructRead || access == RdgAccess::AccelStructWrite;
}

bool Intersect(const nvrhi::TextureSubresourceSet& a, const nvrhi::TextureSubresourceSet& b) noexcept
{
    return a.baseMipLevel < b.baseMipLevel + b.numMipLevels && b.baseMipLevel < a.baseMipLevel + a.numMipLevels &&
           a.baseArraySlice < b.baseArraySlice + b.numArraySlices &&
           b.baseArraySlice < a.baseArraySlice + a.numArraySlices;
}

// Appends an access to the last pass, if it fits with what the pass already declares.
bool AddAccess(std::vector<RdgPass>& passes, std::vector<RdgResource>& resources,
               std::vector<RdgResourceAccess>& accesses, RdgPassId pass, std::uint32_t index,
               RdgResourceType type, RdgAccess access, RdgLoad load, nvrhi::TextureSubresourceSet subresources)
{
    if (!Check(ToIndex(pass) + 1 == passes.size()) || !Check(index < resources.size()))
    {
        return false;
    }
    RdgResource& resource = resources[index];
    const bool isTexture = type == RdgResourceType::Texture;
    const bool fits = !(isTexture ? IsBufferOnly(access) : IsTextureOnly(access)) &&
                      IsAccelStructOnly(access) == (type == RdgResourceType::AccelStruct);
    if (!Check(resource.type == type && fits))
    {
        return false;
    }
    subresources = isTexture ? ResolveSubresources(subresources, resource.texture)
                             : nvrhi::TextureSubresourceSet();
    if (!Check(subresources.numMipLevels > 0 && subresources.numArraySlices > 0))
    {
        return false;
    }

    RdgPass& declared = passes.back();
    const nvrhi::Format format = isTexture ? resource.texture.format : nvrhi::Format::UNKNOWN;
    for (std::uint32_t i = declared.firstAccess; i < declared.firstAccess + declared.accessCount; ++i)
    {
        const RdgResourceAccess& other = accesses[i];
        if (other.resource == index && Intersect(other.subresources, subresources) &&
            !Check(!IsWrite(access) && !IsWrite(other.access) &&
                   RdgAccessRules::CanCombine(RdgAccessRules::ToStates(access, format),
                                              RdgAccessRules::ToStates(other.access, format), isTexture)))
        {
            return false;
        }
    }

    accesses.push_back({index, access, load, subresources});
    ++declared.accessCount;
    resource.accessMask |= ToBit(access);
    return true;
}

// Size, layers and samples that all the attachments of a pass share.
struct AttachmentShape
{
    std::uint32_t width;
    std::uint32_t height;
    std::uint32_t layers;
    std::uint32_t samples;

    bool operator==(const AttachmentShape&) const = default;
};

AttachmentShape ShapeOf(const RdgTextureDesc& desc, std::uint32_t mip, std::uint32_t layers) noexcept
{
    return {std::max(desc.width >> mip, 1u), std::max(desc.height >> mip, 1u), layers, desc.sampleCount};
}

} // namespace

RdgPassBuilder& RdgPassBuilder::Read(RdgTextureId texture, RdgAccess access,
                                     nvrhi::TextureSubresourceSet subresources)
{
    if (Check(!IsWrite(access) && access != RdgAccess::DepthRead))
    {
        AddAccess(m_graph->m_passes, m_graph->m_resources, m_graph->m_accesses, m_pass, ToIndex(texture),
                  RdgResourceType::Texture, access, RdgLoad::Keep, subresources);
    }
    return *this;
}

RdgPassBuilder& RdgPassBuilder::Read(RdgBufferId buffer, RdgAccess access)
{
    if (Check(!IsWrite(access) && access != RdgAccess::DepthRead))
    {
        AddAccess(m_graph->m_passes, m_graph->m_resources, m_graph->m_accesses, m_pass, ToIndex(buffer),
                  RdgResourceType::Buffer, access, RdgLoad::Keep, {});
    }
    return *this;
}

RdgPassBuilder& RdgPassBuilder::Write(RdgTextureId texture, RdgAccess access, RdgLoad load,
                                      nvrhi::TextureSubresourceSet subresources)
{
    if (Check(IsWrite(access) && access != RdgAccess::ColorWrite && access != RdgAccess::DepthWrite &&
              load != RdgLoad::Clear))
    {
        AddAccess(m_graph->m_passes, m_graph->m_resources, m_graph->m_accesses, m_pass, ToIndex(texture),
                  RdgResourceType::Texture, access, load, subresources);
    }
    return *this;
}

RdgPassBuilder& RdgPassBuilder::Write(RdgBufferId buffer, RdgAccess access, RdgLoad load)
{
    if (Check(IsWrite(access) && access != RdgAccess::ColorWrite && access != RdgAccess::DepthWrite &&
              load != RdgLoad::Clear))
    {
        AddAccess(m_graph->m_passes, m_graph->m_resources, m_graph->m_accesses, m_pass, ToIndex(buffer),
                  RdgResourceType::Buffer, access, load, {});
    }
    return *this;
}

RdgPassBuilder& RdgPassBuilder::Read(RdgAccelStructId accelStruct)
{
    if (Check(ToIndex(m_pass) + 1 == m_graph->m_passes.size()) &&
        Check(m_graph->m_passes.back().kind == RdgPassKind::Compute))
    {
        AddAccess(m_graph->m_passes, m_graph->m_resources, m_graph->m_accesses, m_pass, ToIndex(accelStruct),
                  RdgResourceType::AccelStruct, RdgAccess::AccelStructRead, RdgLoad::Keep, {});
    }
    return *this;
}

RdgPassBuilder& RdgPassBuilder::Write(RdgAccelStructId accelStruct)
{
    if (Check(ToIndex(m_pass) + 1 == m_graph->m_passes.size()) &&
        Check(m_graph->m_passes.back().kind == RdgPassKind::Compute))
    {
        AddAccess(m_graph->m_passes, m_graph->m_resources, m_graph->m_accesses, m_pass, ToIndex(accelStruct),
                  RdgResourceType::AccelStruct, RdgAccess::AccelStructWrite, RdgLoad::Discard, {});
    }
    return *this;
}

RdgPassBuilder& RdgPassBuilder::Color(const RdgColorAttachment& attachment)
{
    const std::uint32_t index = ToIndex(attachment.texture);
    if (!Check(ToIndex(m_pass) + 1 == m_graph->m_passes.size()) || !Check(index < m_graph->m_resources.size()))
    {
        return *this;
    }
    const RdgPass& pass = m_graph->m_passes.back();
    const RdgResource& resource = m_graph->m_resources[index];
    if (!Check(pass.kind == RdgPassKind::Raster && pass.colorCount < nvrhi::c_MaxRenderTargets) ||
        !Check(resource.type == RdgResourceType::Texture))
    {
        return *this;
    }
    const RdgTextureDesc& desc = resource.texture;
    const nvrhi::FormatInfo& info = nvrhi::getFormatInfo(desc.format);
    if (!Check(!info.hasDepth && !info.hasStencil && attachment.mipLevel < desc.mipLevels &&
               attachment.sliceCount > 0 && attachment.firstSlice + attachment.sliceCount <= GetSliceCount(desc)))
    {
        return *this;
    }
    const AttachmentShape shape = ShapeOf(desc, attachment.mipLevel, attachment.sliceCount);
    if (pass.colorCount > 0)
    {
        const RdgColorAttachment& first = m_graph->m_colorAttachments[pass.firstColor];
        if (!Check(shape == ShapeOf(m_graph->m_resources[ToIndex(first.texture)].texture, first.mipLevel,
                                    first.sliceCount)))
        {
            return *this;
        }
    }
    if (pass.depth.texture != RdgTextureId::Invalid &&
        !Check(shape == ShapeOf(m_graph->m_resources[ToIndex(pass.depth.texture)].texture, pass.depth.mipLevel,
                                pass.depth.sliceCount)))
    {
        return *this;
    }

    if (AddAccess(m_graph->m_passes, m_graph->m_resources, m_graph->m_accesses, m_pass, index,
                  RdgResourceType::Texture, RdgAccess::ColorWrite, attachment.load,
                  nvrhi::TextureSubresourceSet(attachment.mipLevel, 1, attachment.firstSlice,
                                               attachment.sliceCount)))
    {
        m_graph->m_colorAttachments.push_back(attachment);
        ++m_graph->m_passes.back().colorCount;
    }
    return *this;
}

RdgPassBuilder& RdgPassBuilder::Depth(const RdgDepthAttachment& attachment)
{
    const std::uint32_t index = ToIndex(attachment.texture);
    if (!Check(ToIndex(m_pass) + 1 == m_graph->m_passes.size()) || !Check(index < m_graph->m_resources.size()))
    {
        return *this;
    }
    const RdgPass& pass = m_graph->m_passes.back();
    const RdgResource& resource = m_graph->m_resources[index];
    if (!Check(pass.kind == RdgPassKind::Raster && pass.depth.texture == RdgTextureId::Invalid) ||
        !Check(resource.type == RdgResourceType::Texture) ||
        !Check(!attachment.isReadOnly || attachment.load == RdgLoad::Keep))
    {
        return *this;
    }
    const RdgTextureDesc& desc = resource.texture;
    const nvrhi::FormatInfo& info = nvrhi::getFormatInfo(desc.format);
    if (!Check((info.hasDepth || info.hasStencil) && attachment.mipLevel < desc.mipLevels &&
               attachment.sliceCount > 0 && attachment.firstSlice + attachment.sliceCount <= GetSliceCount(desc)))
    {
        return *this;
    }
    if (pass.colorCount > 0)
    {
        const RdgColorAttachment& first = m_graph->m_colorAttachments[pass.firstColor];
        if (!Check(ShapeOf(desc, attachment.mipLevel, attachment.sliceCount) ==
                   ShapeOf(m_graph->m_resources[ToIndex(first.texture)].texture, first.mipLevel, first.sliceCount)))
        {
            return *this;
        }
    }

    if (AddAccess(m_graph->m_passes, m_graph->m_resources, m_graph->m_accesses, m_pass, index,
                  RdgResourceType::Texture,
                  attachment.isReadOnly ? RdgAccess::DepthRead : RdgAccess::DepthWrite, attachment.load,
                  nvrhi::TextureSubresourceSet(attachment.mipLevel, 1, attachment.firstSlice,
                                               attachment.sliceCount)))
    {
        m_graph->m_passes.back().depth = attachment;
    }
    return *this;
}

RdgPassBuilder& RdgPassBuilder::Flags(RdgPassFlags flags)
{
    if (Check(ToIndex(m_pass) + 1 == m_graph->m_passes.size()))
    {
        m_graph->m_passes.back().flags = m_graph->m_passes.back().flags | flags;
    }
    return *this;
}

void RdgPassBuilder::SetFunction(RdgPassFunction function)
{
    if (Check(ToIndex(m_pass) + 1 == m_graph->m_passes.size()) && Check(!m_graph->m_passes.back().function))
    {
        m_graph->m_passes.back().function = std::move(function);
    }
}

} // namespace reality::rendercore
