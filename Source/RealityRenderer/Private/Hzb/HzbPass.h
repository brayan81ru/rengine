#pragma once

#include "Hzb/HzbView.h"

#include <RealityCore/Math/Glm.h>
#include <RealityRHI/Platform/Extent2D.h>
#include <RealityRenderCore/RDG/RdgTextureId.h>
#include <RealityRenderCore/Shaders/ComputePipelineId.h>

#include <nvrhi/nvrhi.h>

#include <cstdint>
#include <memory>

namespace reality::rendercore
{
class RenderGraph;
}

namespace reality::renderer
{

struct RelativeCamera;
struct RendererContext;

// The hierarchical depth buffer: each texel of the mip m has the farthest depth of the 2^(m+1) x 2^(m+1) pixels that it
// covers. Depth is reversed, so the farthest is the smallest. If the nearest point of a box is farther than that,
// something hides it.
//
// The size of the mip 0 is half of the one of the depth, rounded up to a power of two: every texel covers exactly four
// of the previous mip, and pixel >> (m + 1) is its place. There is nothing to round, and no sampler: neither
// rhi::DeviceFeature::SamplerMinMax nor a second way for the devices without it, such as MoltenVK 1.4.1. What is out of
// the depth counts as 1, the nearest, which does not change a minimum.
//
// The texture is not transient: the first pass of the next frame tests against it. It has only the depth of the first
// pass of its frame, which is enough: what the second pass drew is visible, and the next first pass draws it.
//
// Sources: Greene, Kass and Miller, "Hierarchical Z-Buffer Visibility", SIGGRAPH 1993; Haar and Aaltonen, "GPU-Driven
// Rendering Pipelines", SIGGRAPH 2015.
//
// Ownership: SceneRenderer. Threads: the Render Thread.
class HzbPass
{
public:
    static constexpr nvrhi::Format kFormat = nvrhi::Format::R32_FLOAT;
    // Each dispatch writes several mips, with the memory shared by its group of threads.
    static constexpr std::uint32_t kMipsPerDispatch = 4;

    // nullptr, with the reason logged, if something could not be created. It blocks until the pipelines are ready.
    static std::unique_ptr<HzbPass> Create(const RendererContext& context);

    HzbPass(const HzbPass&) = delete;
    HzbPass& operator=(const HzbPass&) = delete;

    // Mip 0. depthExtent: not empty (asserted). Pure functions.
    static rhi::Extent2D GetExtent(rhi::Extent2D depthExtent) noexcept;
    static std::uint32_t GetMipCount(rhi::Extent2D depthExtent) noexcept; // Down to 1x1.

    // Once for each graph with occlusion culling, before anything else of this class. extent: of the depth of this
    // frame. It makes the texture again if its size changes. false, with the reason logged, if it could not: draw
    // without occlusion.
    bool BeginFrame(rendercore::RenderGraph& graph, const RelativeCamera& camera, rhi::Extent2D extent);

    // The one of the previous frame. Not valid if that frame did not make it, or it had another size.
    HzbView GetPrevious() const noexcept { return m_previous; }

    // Declares the passes that make the one of this frame, over the same texture: whoever reads the previous one must
    // have been declared. depth: D32, already with the first pass. At most once for each graph.
    HzbView AddPasses(rendercore::RenderGraph& graph, rendercore::RdgTextureId depth);

    // For a frame without occlusion culling: what it has is no longer the one of the previous frame.
    void Invalidate() noexcept { m_hasHistory = false; }

private:
    explicit HzbPass(const RendererContext& context) noexcept;

    const RendererContext& m_context;
    nvrhi::BindingLayoutHandle m_layout;
    // Its source is the depth or a mip of the pyramid: the shader reads both in the same way.
    rendercore::ComputePipelineId m_pipeline = rendercore::ComputePipelineId::Invalid;
    nvrhi::TextureHandle m_texture;
    rhi::Extent2D m_depthExtent; // Of m_texture. The one of the last BeginFrame.
    rhi::Extent2D m_failedExtent; // The last one without memory for it, to log it only once. Empty: none.

    // Of the frame that made m_texture. The origin is the one of WorldOrigin: the relative space of each frame is not
    // the same one.
    glm::dvec3 m_origin{0.0};
    glm::mat4 m_viewProjection{1.0f};
    bool m_hasHistory = false;

    // Of the current graph.
    rendercore::RdgTextureId m_id = rendercore::RdgTextureId::Invalid;
    HzbView m_previous;
    glm::dvec3 m_currentOrigin{0.0};
    glm::mat4 m_currentViewProjection{1.0f};
};

} // namespace reality::renderer
