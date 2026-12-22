#pragma once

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

struct RendererContext;

// The table of the specular BRDF integrated over the hemisphere, which does not depend on the environment. Direct
// lighting needs it too, for the energy that a single bounce between microfacets loses.
//
// u: NoV; v: perceptual roughness; both at the centers of the texels, read with linear filter and clamp. With
// Gv = V * NoL * 4 * VoH / NoH, over samples of GGX with roughness = perceptual roughness^2:
//   r = average of Gv * (1 - VoH)^5      g = average of Gv
// so the reflectance for an f90 of 1 is E = lerp(r, g, f0), and the compensation is 1 + f0 * (1 / g - 1).
//
// Source: Filament, DFV_Multiscatter of libs/ibl/src/CubemapIBL.cpp (Apache 2.0), which stores the rows upside down;
// Karis, "Real Shading in Unreal Engine 4", SIGGRAPH 2013; Lagarde and Golubev, "Practical multiple scattering
// compensation for microfacet models", 2018.
//
// Ownership: SceneRenderer. Threads: the Render Thread.
class DfgLut
{
public:
    static constexpr std::uint32_t kSize = 128; // Of each side, as in Filament.
    static constexpr std::uint32_t kSampleCount = 1024;
    // Vulkan does not require RG16_FLOAT for storage. b and a are 0.
    static constexpr nvrhi::Format kFormat = nvrhi::Format::RGBA16_FLOAT;

    // nullptr, with the reason logged, if the texture or the pipeline could not be created.
    static std::unique_ptr<DfgLut> Create(const RendererContext& context);

    DfgLut(const DfgLut&) = delete;
    DfgLut& operator=(const DfgLut&) = delete;

    // Imports the texture in the graph, and declares the pass that fills it until one has been recorded. Whoever reads
    // it declares it with the id.
    rendercore::RdgTextureId AddToGraph(rendercore::RenderGraph& graph);

private:
    explicit DfgLut(const RendererContext& context) noexcept;

    const RendererContext& m_context;
    nvrhi::TextureHandle m_texture; // In the ShaderResource state outside of the graph.
    nvrhi::BindingLayoutHandle m_layout;
    nvrhi::BindingSetHandle m_set;
    rendercore::ComputePipelineId m_pipeline = rendercore::ComputePipelineId::Invalid;
    bool m_isFilled = false; // Set by the function of the pass: a graph may not be executed.
};

} // namespace reality::renderer
