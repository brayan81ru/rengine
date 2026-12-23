#pragma once

#include "Lighting/LightingBindings.h"
#include "ShaderTypes/EnvironmentConstants.h"
#include "ShaderTypes/LightingConstants.h"

#include <RealityRenderCore/Shaders/GraphicsPipelineId.h>
#include <RealityRenderer/Scene/DirectionalLightProxy.h>

#include <nvrhi/nvrhi.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

namespace reality::rendercore
{
class RenderGraph;
}

namespace reality::renderer
{

class MaterialPrograms;
struct GBuffer;
struct LightingInputs;
struct RendererContext;

// Lights the G-buffer: adds to sceneColor, where there is geometry, the light of the directional,
// point and spot lights and of the environment. A triangle that covers the image, with a read-only depth test that
// rejects the sky, and additive blending. The Sun is multiplied by LightingInputs::sunVisibility. One for each shading
// model of MaterialPrograms that the scene uses, with the shader of its base, which discards the pixels of the others.
// What follows is the one of Core_PBR.
//
// The BRDF is the standard model of Filament with high quality, in Shaders/Core_PBR/Brdf.hlsli. A surface is shaded as
// a dielectric and as a metal, and the light of both is interpolated with metallic, for lights and environment.
// Filament interpolates f0 and the diffuse color instead, and loses up to 24 % of the energy with intermediate values;
// with 0 and 1 the result is the same. For each material:
// - Perceptual roughness of at least 0.045, the minimum of Filament on desktop, and roughness = its square.
// - Dielectric: diffuseColor = baseColor; f0 = 0.16 * reflectance^2. Metal: diffuseColor = 0; f0 = baseColor.
//   f90 = saturate(dot(f0, 50 * 0.33)). NoV of at least 1e-4.
// - Specular: D of GGX, V of Smith correlated in height, F of Schlick, times 1 + f0 * (1 / dfg.g - 1). Diffuse: Lambert.
// - Point and spot lights: those of the cell of LightGrid, with the attenuation of PunctualLightProxy.
// - The Sun is an area light: both lobes take the direction of its disc that is nearest to the reflection.
// - Environment, with E = lerp(dfg.r, dfg.g, f0): specular of the map in the dominant direction, times E and the same
//   compensation; diffuse of the irradiance, times diffuseColor and 1 - E. The occlusion of the material only
//   affects the environment: the diffuse as it is, and the specular with the approximation of Lagarde.
//
// Sources: Filament, shaders/src/surface_brdf.fs, surface_shading_model_standard.fs, surface_light_directional.fs,
// surface_light_punctual.fs, surface_light_indirect.fs and surface_ambient_occlusion.fs (Apache 2.0), and "Physically
// Based Rendering in Filament".
//
// Ownership: SceneRenderer. Threads: the Render Thread.
class LightingPass
{
public:
    // nullptr, with the reason logged, if something could not be created. It blocks until the pipelines are ready: they
    // have no fallback. view: FrameBuffers::GetViewBuffer. programs: only used here.
    static std::unique_ptr<LightingPass> Create(const RendererContext& context, nvrhi::IBuffer& view,
                                                const MaterialPrograms& programs);

    LightingPass(const LightingPass&) = delete;
    LightingPass& operator=(const LightingPass&) = delete;

    // shadowed: the place in lights of LightingConstants::shadowedDirectionalLight.
    // The first LightingConstants::kMaxDirectionalLights of the lights with illuminance, from the brightest: those of
    // equal illuminance, in their order. It is logged once if there are more. A pure function.
    static LightingConstants MakeConstants(std::span<const DirectionalLightProxy> lights, float exposure,
                                           std::optional<std::size_t> shadowed);

    // At most once for each graph. Without a valid LightingInputs::lightGrid it declares nothing.
    // shadingModels: those that the pixels may have, without repetitions. See MaterialPrograms::GetShadingModel.
    void AddPass(rendercore::RenderGraph& graph, const GBuffer& gbuffer, const LightingInputs& inputs,
                 std::span<const std::uint32_t> shadingModels);

private:
    LightingPass(const RendererContext& context, nvrhi::IBuffer& view) noexcept;

    const RendererContext& m_context;
    nvrhi::BufferHandle m_viewBuffer;
    LightingBindings::Resources m_resources;
    nvrhi::BindingLayoutHandle m_layout; // Its set comes from the BindingSetCache: the G-buffer is transient.
    std::vector<rendercore::GraphicsPipelineId> m_pipelines; // By shading model.
    // Until the graph is executed.
    std::vector<std::uint32_t> m_shadingModels;
    LightingConstants m_lighting;
    EnvironmentConstants m_environment;
};

} // namespace reality::renderer
