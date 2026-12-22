#pragma once

#include "Resources/DynamicBuffer.h"

#include <RealityRenderCore/RDG/RdgTextureId.h>
#include <RealityRenderCore/Shaders/GraphicsPipelineId.h>
#include <RealityRenderer/UI/UiQuadKind.h>

#include <nvrhi/nvrhi.h>

#include <array>
#include <cstddef>
#include <memory>

namespace reality::rendercore
{
class RenderGraph;
}

namespace reality::renderer
{

class UiDrawList;
struct RendererContext;

// Paints the quads over the output with Core_2D_Sprites_UI and Core_Fonts_UI. Unlit, without depth, one instanced draw
// of six vertices for each batch. The shaders give premultiplied colors: ONE, INV_SRC_ALPHA. The hardware blends in
// linear space if the output is sRGB; in any other format, with the encoded values.
//
// Core_Fonts_UI: with d the median of RGB, opacity = saturate((d - 0.5) * max(distanceRange, 1) + 0.5). See FontFormat.
//
// Bindings of Shaders/Core_UI/Ui.hlsli, after the sets of the bindless tables and with every offset 0:
//   0  StructuredBuffer<UiQuadData>
//   1  SamplerState[2], by UiFilter; clamp
//   -  push constants, UiConstants (slot 2 for NVRHI)
//
// Ownership: SceneRenderer. Threads: the Render Thread.
class UiPass
{
public:
    // nullptr, with the reason logged, if something could not be created.
    static std::unique_ptr<UiPass> Create(const RendererContext& context, nvrhi::Format outputFormat);

    UiPass(const UiPass&) = delete;
    UiPass& operator=(const UiPass&) = delete;

    // Nothing is declared if there is nothing to draw. draws: until the graph has been executed. output: its contents
    // are kept.
    void AddPass(rendercore::RenderGraph& graph, const UiDrawList& draws, rendercore::RdgTextureId output);

private:
    UiPass(const RendererContext& context, nvrhi::Format outputFormat) noexcept;

    const RendererContext& m_context;
    nvrhi::Format m_outputFormat;
    std::unique_ptr<DynamicBuffer> m_quads;
    nvrhi::BindingLayoutHandle m_layout;
    // Its own and not of the BindingSetCache, whose frame starts in SceneRenderer::AddPasses: this pass may be alone.
    // Made again when the buffer grows.
    nvrhi::BindingSetHandle m_set;
    nvrhi::IBuffer* m_setBuffer = nullptr; // The one of m_set, to compare.
    std::array<rendercore::GraphicsPipelineId, static_cast<std::size_t>(UiQuadKind::Count)> m_pipelines{};
};

} // namespace reality::renderer
