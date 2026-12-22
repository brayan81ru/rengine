#pragma once

#include "ScreenRect.h"

#include <RealityRHI/Bindless/BindlessTextureIndex.h>
#include <RealityRHI/Platform/Extent2D.h>
#include <RealityRenderCore/Shaders/GraphicsPipelineId.h>

#include <nvrhi/nvrhi.h>

#include <memory>

namespace reality::rhi
{
class BindlessTables;
class Device;
class SamplerCache;
} // namespace reality::rhi

namespace reality::rendercore
{
class PipelineLibrary;
} // namespace reality::rendercore

namespace reality::sandbox
{

// Draws textured rectangles, picking each texture by its bindless index (Shaders/Sandbox/Quad.hlsl).
//
// Lifetime: the tables and the pipeline library must outlive it.
// Threads: the thread that records the command list.
class QuadRenderer
{
public:
    // nullptr, with the reason logged, if the pipeline cannot be created.
    static std::unique_ptr<QuadRenderer> Create(rhi::Device& device, rendercore::PipelineLibrary& pipelines,
                                                const rhi::BindlessTables& tables, rhi::SamplerCache& samplers,
                                                nvrhi::Format colorFormat);

    // Between open and close. rect in screen coordinates of a window of windowSize, which covers the
    // whole framebuffer. border: width of the white frame, as a fraction of the rectangle.
    void Draw(nvrhi::ICommandList& commands, nvrhi::IFramebuffer& framebuffer, rhi::Extent2D windowSize,
              const ScreenRect& rect, rhi::BindlessTextureIndex texture, float border = 0.0f);

private:
    QuadRenderer(rendercore::PipelineLibrary& pipelines, const rhi::BindlessTables& tables) noexcept;

    rendercore::PipelineLibrary& m_pipelines;
    const rhi::BindlessTables& m_tables;
    rendercore::GraphicsPipelineId m_pipeline = rendercore::GraphicsPipelineId::Invalid;
    nvrhi::BindingSetHandle m_bindings;
};

} // namespace reality::sandbox
