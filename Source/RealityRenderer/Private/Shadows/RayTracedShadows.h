#pragma once

#include "Resources/OnDemandPipeline.h"

#include <RealityCore/Math/Glm.h>
#include <RealityRHI/Platform/Extent2D.h>
#include <RealityRenderCore/RDG/RdgTextureId.h>

#include <nvrhi/nvrhi.h>

#include <array>
#include <cstdint>
#include <memory>

namespace reality::rendercore
{
class RenderGraph;
}

namespace reality::renderer
{

class SceneBindings;
struct DirectionalLightProxy;
struct GBuffer;
struct RayShadowSettings;
struct RayTracingView;
struct RelativeCamera;
struct RendererContext;
struct SceneBufferIds;

// The shadow of the Sun traced with rays, as a texture with the meaning of that of ShadowMaskPass.
//
// Compute passes: one ray per pixel towards a point of the disc of the Sun; what each tile of pixels sees, and up to
// where its penumbra reaches; a blur with the shape of the penumbra on the surface, twice; and the mix with the previous
// frames, limited by what this one sees. Shaders/RayTracing/Shadows. See docs/architecture/raytracing.md.
//
// It keeps the result and the distances of the previous frame.
//
// Ownership: SceneRenderer, which only has it with ray tracing. Threads: the Render Thread.
class RayTracedShadows
{
public:
    // Requires RendererContext::isRayTracing (asserted). nullptr, with the reason logged, if something could not be
    // created: the cascades are used. It does not request its pipelines.
    // bindings: must outlive it. view: FrameBuffers::GetViewBuffer.
    static std::unique_ptr<RayTracedShadows> Create(const RendererContext& context, const SceneBindings& bindings,
                                                    nvrhi::IBuffer& view);

    RayTracedShadows(const RayTracedShadows&) = delete;
    RayTracedShadows& operator=(const RayTracedShadows&) = delete;

    // Requests the pipelines, the first time, without waiting. true once all of them are ready.
    bool PreparePipelines();

    // The same, and creates the textures that are kept between frames, if the size has changed. false if the pipelines are not
    // ready or, with the reason logged, if something could not be created: use the cascades.
    bool Prepare(rhi::Extent2D extent);

    // At most once for each graph, after the G-buffer and after Prepare with its size (asserted). rayTracing: valid
    // (asserted). nearPlane: of the camera. If the light jumps, what is kept is dropped. The result: x of the texture is
    // how much of the Sun each pixel sees.
    rendercore::RdgTextureId AddPasses(rendercore::RenderGraph& graph, const GBuffer& gbuffer,
                                       const SceneBufferIds& sceneBuffers, const RayTracingView& rayTracing,
                                       const RelativeCamera& camera, const DirectionalLightProxy& light,
                                       const RayShadowSettings& settings, float nearPlane);

    // For a frame without these passes: what is kept is no longer of the previous frame.
    void Invalidate() noexcept { m_hasHistory = false; }

    // Another scene: the sequence of the noise starts again too, so the image does not depend on what was drawn before.
    void Reset() noexcept
    {
        m_hasHistory = false;
        m_frame = 0;
    }

private:
    enum Pass : std::uint32_t
    {
        kTrace,
        kClassify,
        kDilateTiles,
        kFilter,
        kAccumulate,
        kPassCount
    };

    RayTracedShadows(const RendererContext& context, const SceneBindings& bindings, nvrhi::IBuffer& view) noexcept;

    bool CreateLayouts();

    const RendererContext& m_context;
    const SceneBindings& m_bindings;
    nvrhi::BufferHandle m_viewBuffer;
    std::array<nvrhi::BindingLayoutHandle, kPassCount> m_layouts;
    std::array<OnDemandComputePipeline, kPassCount> m_pipelines;
    std::array<nvrhi::TextureHandle, 2> m_history; // One is read while the other is written.
    std::array<nvrhi::TextureHandle, 2> m_distances;
    glm::vec3 m_toLight{0.0f}; // Of the previous frame.
    rhi::Extent2D m_extent;
    std::uint32_t m_frame = 0;
    bool m_hasHistory = false;
};

} // namespace reality::renderer
