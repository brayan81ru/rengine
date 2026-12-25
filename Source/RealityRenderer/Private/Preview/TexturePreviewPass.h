#pragma once

#include "Resources/OnDemandPipeline.h"

#include <RealityRenderCore/RDG/RdgTextureId.h>

#include <nvrhi/nvrhi.h>

#include <memory>

namespace reality::rendercore
{
class RenderGraph;
}

namespace reality::renderer
{

class TextureResources;
struct RendererContext;
struct TexturePreviewProxy;

// Shows a mip of a texture of the assets instead of the scene. See TexturePreviewProxy and Shaders/Preview.
//
// Ownership: SceneRenderer. Threads: the Render Thread.
class TexturePreviewPass
{
public:
    // nullptr, with the reason logged, if something could not be created. The pipeline is not requested until a texture is
    // shown.
    static std::unique_ptr<TexturePreviewPass> Create(const RendererContext& context, nvrhi::Format outputFormat);

    TexturePreviewPass(const TexturePreviewPass&) = delete;
    TexturePreviewPass& operator=(const TexturePreviewPass&) = delete;

    // Writes the whole of output: only with the background if there is no such 2D texture, or while the pipeline is not
    // ready.
    void AddPass(rendercore::RenderGraph& graph, const TextureResources& textures, const TexturePreviewProxy& preview,
                 rendercore::RdgTextureId output);

private:
    TexturePreviewPass(const RendererContext& context, nvrhi::Format outputFormat) noexcept;

    const RendererContext& m_context;
    nvrhi::Format m_outputFormat;
    nvrhi::BindingLayoutHandle m_layout;
    OnDemandGraphicsPipeline m_pipeline;
};

} // namespace reality::renderer
