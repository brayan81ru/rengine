#pragma once

#include "Environment/EnvironmentTextures.h"

#include <RealityRHI/Bindless/BindlessTextureIndex.h>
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

// The compute passes that filter an environment, in Shaders/Environment/Prefilter.hlsl:
// 1. ProjectCS: the equirectangular texture to the mip 0 of a transient cube, choosing the mip whose texels have the
//    size of those of the cube. Limited to the largest finite value of 16-bit floats.
// 2. DownsampleCS, once for each mip: the average of 2x2 texels.
// 3. SpecularCS, once for each mip of the result: importance sampling of GGX, weighted by NoL. Each sample reads the
//    mip of the cube that covers its solid angle, plus a bias of 1 (K = 4 in Filament), which removes the noise. Mip 0,
//    without roughness, is a copy.
// 4. IrradianceCS: the 9 coefficients of spherical harmonics, from a small mip and weighted by the solid angle of each
//    texel.
//
// Sources: Filament, roughnessFilter of libs/ibl/src/CubemapIBL.cpp and libs/ibl/src/CubemapSH.cpp (Apache 2.0); Karis,
// SIGGRAPH 2013; Krivanek and Colbert, "Real-time Shading with Filtered Importance Sampling", EGSR 2008; Ramamoorthi and
// Hanrahan, "An Efficient Representation for Irradiance Environment Maps", SIGGRAPH 2001.
//
// Ownership: EnvironmentMaps. Threads: the Render Thread.
class EnvironmentPrefilter
{
public:
    // nullptr, with the reason logged, if a pipeline could not be created.
    static std::unique_ptr<EnvironmentPrefilter> Create(const RendererContext& context);

    EnvironmentPrefilter(const EnvironmentPrefilter&) = delete;
    EnvironmentPrefilter& operator=(const EnvironmentPrefilter&) = delete;

    // Fills output, whose specular cube has size texels per side and mipCount mips. source: a 2D texture.
    // sourceWidth: its width, in texels.
    void AddPasses(rendercore::RenderGraph& graph, rhi::BindlessTextureIndex source, std::uint32_t sourceWidth,
                   const EnvironmentTextures& output, std::uint32_t size, std::uint32_t mipCount,
                   std::uint32_t sampleCount);

    // Of each mip of the specular cube: the inverse of lod = maxLod * r * (2 - r), so 1 - sqrt(1 - mip / maxLod). 0 if
    // there is only one mip.
    static float GetPerceptualRoughness(std::uint32_t mip, std::uint32_t mipCount) noexcept;

private:
    explicit EnvironmentPrefilter(const RendererContext& context) noexcept;

    const RendererContext& m_context;
    nvrhi::SamplerHandle m_equirectSampler; // Repeats in u, clamps in v.
    nvrhi::SamplerHandle m_cubeSampler;
    nvrhi::BindingLayoutHandle m_projectLayout; // Its source is in the bindless table.
    nvrhi::BindingLayoutHandle m_cubeLayout; // Of the other passes that write a cube.
    nvrhi::BindingLayoutHandle m_irradianceLayout;
    rendercore::ComputePipelineId m_project = rendercore::ComputePipelineId::Invalid;
    rendercore::ComputePipelineId m_downsample = rendercore::ComputePipelineId::Invalid;
    rendercore::ComputePipelineId m_specular = rendercore::ComputePipelineId::Invalid;
    rendercore::ComputePipelineId m_irradiance = rendercore::ComputePipelineId::Invalid;
};

} // namespace reality::renderer
