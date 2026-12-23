#include "Shadows/ShadowMaps.h"

#include "RendererContext.h"
#include "RendererLogCategories.h"
#include "Resources/GpuFactory.h"
#include "Shadows/ShadowCeilingPass.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Log/Log.h>
#include <RealityRenderCore/RDG/RenderGraph.h>

namespace reality::renderer
{

ShadowMaps::UpdateResult ShadowMaps::Update(std::uint32_t resolution, std::uint32_t count)
{
    if (resolution == m_resolution && count == m_count)
    {
        return m_texture || count == 0 ? UpdateResult::Same : UpdateResult::Failed;
    }
    // First, so that both do not need memory at once: the frames that use it keep it alive.
    m_texture = nullptr;
    m_ceilings = nullptr;
    m_resolution = resolution;
    m_count = count;
    if (count == 0)
    {
        return UpdateResult::Same;
    }
    nvrhi::TextureDesc desc;
    desc.dimension = nvrhi::TextureDimension::Texture2DArray;
    desc.width = resolution;
    desc.height = resolution;
    desc.arraySize = 2 * count;
    desc.format = kFormat;
    desc.isRenderTarget = true;
    desc.debugName = "Shadow maps";
    desc.enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource);
    m_texture = GpuFactory::CreateTexture(m_context.device, desc);
    desc.width = resolution / ShadowCeilingPass::kTileTexels;
    desc.height = desc.width;
    desc.format = ShadowCeilingPass::kFormat;
    desc.isRenderTarget = false;
    desc.isUAV = true;
    desc.debugName = "Ceilings of the shadow maps";
    m_ceilings = m_texture ? GpuFactory::CreateTexture(m_context.device, desc) : nullptr;
    if (!m_ceilings)
    {
        m_texture = nullptr;
        REALITY_LOG(LogRenderer, Error, "There are no shadows of the Sun: {} maps of {} texels could not be created",
                    2 * count, resolution);
        return UpdateResult::Failed;
    }
    return UpdateResult::Created;
}

rendercore::RdgTextureId ShadowMaps::Import(rendercore::RenderGraph& graph) const
{
    REALITY_ASSERT(m_texture);
    return graph.ImportTexture("ShadowMaps", *m_texture);
}

rendercore::RdgTextureId ShadowMaps::ImportCeilings(rendercore::RenderGraph& graph) const
{
    REALITY_ASSERT(m_ceilings);
    return graph.ImportTexture("ShadowCeilings", *m_ceilings);
}

} // namespace reality::renderer
