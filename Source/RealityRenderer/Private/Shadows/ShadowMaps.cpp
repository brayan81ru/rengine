#include "Shadows/ShadowMaps.h"

#include "RendererContext.h"
#include "RendererLogCategories.h"
#include "Resources/GpuFactory.h"
#include "Shadows/CascadeSettings.h"
#include "Shadows/ShadowCeilingPass.h"
#include "Shadows/ShadowTextureFactory.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Log/Log.h>
#include <RealityRenderCore/RDG/RenderGraph.h>

namespace reality::renderer
{

ShadowMaps::UpdateResult ShadowMaps::Update(std::uint32_t resolution, std::uint32_t count)
{
    if (resolution == m_askedResolution && count == m_count)
    {
        return m_fixed || count == 0 ? UpdateResult::Same : UpdateResult::Failed;
    }
    // First, so that both do not need memory at once: the frames that use them keep them alive.
    m_fixed = nullptr;
    m_composed = nullptr;
    m_ceilings = nullptr;
    m_resolution = 0;
    m_askedResolution = resolution;
    m_count = count;
    if (count == 0)
    {
        return UpdateResult::Same;
    }
    nvrhi::TextureDesc desc;
    desc.dimension = nvrhi::TextureDimension::Texture2DArray;
    desc.width = resolution;
    desc.height = resolution;
    desc.arraySize = count;
    desc.format = kFormat;
    desc.isRenderTarget = true;
    desc.debugName = "Fixed shadow maps";
    desc.enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource);
    m_fixed = ShadowTextureFactory::CreateSquare(m_context, desc, CascadeSettings::kMinResolution);
    if (m_fixed)
    {
        desc.width = m_fixed->getDesc().width;
        desc.height = desc.width;
        desc.debugName = "Composed shadow maps";
        m_composed = GpuFactory::CreateTexture(m_context.device, desc);
        m_resolution = desc.width;
    }
    desc.width = desc.width / ShadowCeilingPass::kTileTexels;
    desc.height = desc.width;
    desc.arraySize = 2 * count;
    desc.mipLevels = ShadowCeilingPass::kLevels;
    desc.format = ShadowCeilingPass::kFormat;
    desc.isRenderTarget = false;
    desc.isUAV = true;
    desc.debugName = "Ceilings of the shadow maps";
    m_ceilings = m_composed ? GpuFactory::CreateTexture(m_context.device, desc) : nullptr;
    if (!m_ceilings)
    {
        m_fixed = nullptr;
        m_composed = nullptr;
        m_resolution = 0;
        REALITY_LOG(LogRenderer, Error, "There are no shadows of the Sun: {} maps of {} texels could not be created",
                    2 * count, resolution);
        return UpdateResult::Failed;
    }
    return UpdateResult::Created;
}

rendercore::RdgTextureId ShadowMaps::ImportFixed(rendercore::RenderGraph& graph) const
{
    REALITY_ASSERT(m_fixed);
    return graph.ImportTexture("FixedShadowMaps", *m_fixed);
}

rendercore::RdgTextureId ShadowMaps::ImportComposed(rendercore::RenderGraph& graph) const
{
    REALITY_ASSERT(m_composed);
    return graph.ImportTexture("ComposedShadowMaps", *m_composed);
}

rendercore::RdgTextureId ShadowMaps::ImportCeilings(rendercore::RenderGraph& graph) const
{
    REALITY_ASSERT(m_ceilings);
    return graph.ImportTexture("ShadowCeilings", *m_ceilings);
}

} // namespace reality::renderer
