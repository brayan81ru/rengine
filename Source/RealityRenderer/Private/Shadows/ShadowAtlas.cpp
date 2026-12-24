#include "Shadows/ShadowAtlas.h"

#include "RendererContext.h"
#include "RendererLogCategories.h"
#include "Resources/GpuFactory.h"
#include "Shadows/LocalShadowSettings.h"
#include "Shadows/ShadowCeilingPass.h"
#include "Shadows/ShadowMaps.h"
#include "Shadows/ShadowTextureFactory.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Log/Log.h>
#include <RealityRenderCore/RDG/RenderGraph.h>

namespace reality::renderer
{

static_assert(ShadowAtlas::kFormat == ShadowMaps::kFormat);
static_assert(LocalShadowSettings::kMinSide % ShadowCeilingPass::kLastTileTexels == 0);

ShadowAtlas::UpdateResult ShadowAtlas::Update(std::uint32_t size, std::uint32_t pageCount)
{
    if (size == m_askedSize && pageCount == m_askedPageCount)
    {
        return m_texture || pageCount == 0 ? UpdateResult::Same : UpdateResult::Failed;
    }
    // First, so that both do not need memory at once: the frames that use them keep them alive.
    m_texture = nullptr;
    m_ceilings = nullptr;
    m_size = 0;
    m_pageCount = 0;
    m_askedSize = size;
    m_askedPageCount = pageCount;
    if (pageCount == 0)
    {
        return UpdateResult::Same;
    }
    nvrhi::TextureDesc desc;
    desc.dimension = nvrhi::TextureDimension::Texture2DArray;
    desc.width = size;
    desc.height = size;
    desc.arraySize = 2 * pageCount;
    desc.format = kFormat;
    desc.isRenderTarget = true;
    desc.debugName = "Shadow atlas";
    desc.enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource);
    m_texture = ShadowTextureFactory::CreateSquare(m_context, desc, LocalShadowSettings::kMinAtlasSize);
    if (m_texture)
    {
        m_size = m_texture->getDesc().width;
        desc.width = m_size / ShadowCeilingPass::kTileTexels;
        desc.height = desc.width;
        desc.mipLevels = ShadowCeilingPass::kLevels;
        desc.format = ShadowCeilingPass::kFormat;
        desc.isRenderTarget = false;
        desc.isUAV = true;
        desc.debugName = "Ceilings of the shadow atlas";
        m_ceilings = GpuFactory::CreateTexture(m_context.device, desc);
    }
    if (!m_ceilings)
    {
        m_texture = nullptr;
        m_size = 0;
        REALITY_LOG(LogRenderer, Error,
                    "There are no shadows of point and spot lights: an atlas of {} pages of {} texels could not be created",
                    pageCount, size);
        return UpdateResult::Failed;
    }
    m_pageCount = pageCount;
    return UpdateResult::Created;
}

rendercore::RdgTextureId ShadowAtlas::Import(rendercore::RenderGraph& graph) const
{
    REALITY_ASSERT(m_texture);
    return graph.ImportTexture("ShadowAtlas", *m_texture);
}

rendercore::RdgTextureId ShadowAtlas::ImportCeilings(rendercore::RenderGraph& graph) const
{
    REALITY_ASSERT(m_ceilings);
    return graph.ImportTexture("ShadowAtlasCeilings", *m_ceilings);
}

} // namespace reality::renderer
