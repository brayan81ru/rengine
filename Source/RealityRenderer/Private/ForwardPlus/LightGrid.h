#pragma once

#include "ForwardPlus/LightGridView.h"
#include "ForwardPlus/PunctualLightList.h"
#include "Resources/DynamicBuffer.h"
#include "ShaderTypes/LightGridConstants.h"

#include <RealityRHI/Platform/Extent2D.h>
#include <RealityRenderCore/Shaders/ComputePipelineId.h>

#include <nvrhi/nvrhi.h>

#include <cstdint>
#include <memory>
#include <span>

namespace reality::rendercore
{
class RenderGraph;
}

namespace reality::renderer
{

struct LightGridSettings;
struct RelativeCamera;
struct RendererContext;
struct SceneProxy;

// Which lights reach each cell of the view, in a compute shader: Shaders/ForwardPlus/BuildLightGrid.hlsl. A cell tests the
// sphere of every light and, for a spot, its cone, against its box in view space. The result is a mask of bits and not a
// list, so it has a known size, nothing can overflow, and the lights of a pixel are always added in the same order.
//
// The same grid lights the opaque surfaces in LightingPass and the translucent ones in ForwardPass: both see the same
// lights.
//
// Sources: Olsson, Billeter and Assarsson, "Clustered Deferred and Forward Shading", HPG 2012; Drobot, "Improved Culling
// for Tiled and Clustered Rendering", SIGGRAPH 2017, for the masks.
//
// Ownership: SceneRenderer. Threads: the Render Thread.
class LightGrid
{
public:
    // nullptr, with the reason logged, if something could not be created. It blocks until the pipeline is ready.
    static std::unique_ptr<LightGrid> Create(const RendererContext& context);

    LightGrid(const LightGrid&) = delete;
    LightGrid& operator=(const LightGrid&) = delete;

    // Declares the passes that send the lights and fill the grid. At most once for each graph, before LightingPass.
    // extent: of the image. nearPlane: CameraProxy::nearPlane. Not valid, with the reason logged, if a buffer could not
    // be created: shade without these lights. shadowOfLight: LocalShadowView::shadowOfLight.
    LightGridView AddPasses(rendercore::RenderGraph& graph, const SceneProxy& scene, const RelativeCamera& camera,
                            float nearPlane, rhi::Extent2D extent, const LightGridSettings& settings,
                            std::span<const std::uint32_t> shadowOfLight = {});

    // Of the last AddPasses: those that can be seen.
    std::uint32_t GetLightCount() const noexcept { return m_constants.lightCount; }

private:
    explicit LightGrid(const RendererContext& context) noexcept;

    const RendererContext& m_context;
    PunctualLightList m_lights;
    std::unique_ptr<DynamicBuffer> m_lightBuffer;
    nvrhi::BufferHandle m_constantsBuffer; // Volatile, LightGridConstants.
    nvrhi::BindingLayoutHandle m_layout; // Its set comes from the BindingSetCache: the cells are transient.
    rendercore::ComputePipelineId m_pipeline = rendercore::ComputePipelineId::Invalid;
    LightGridConstants m_constants; // Until the graph is executed.
};

} // namespace reality::renderer
