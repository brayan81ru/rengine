#pragma once

#include "ForwardPlus/TranslucentDraw.h"
#include "ShaderTypes/EnvironmentConstants.h"
#include "ShaderTypes/LightingConstants.h"

#include <RealityRenderCore/Shaders/GraphicsPipelineId.h>

#include <nvrhi/nvrhi.h>

#include <array>
#include <cstdint>
#include <memory>
#include <span>

namespace reality::rendercore
{
class RenderGraph;
}

namespace reality::renderer
{

class MeshTables;
class SceneBindings;
struct GBuffer;
struct LightingInputs;
struct RendererContext;
struct SceneBufferIds;

// Draws and lights the translucent surfaces over sceneColor, after SkyPass and before the tonemap. With the functions of
// Shaders/Core_PBR and the lights of LightingPass: a surface with an alpha of 1 has the same color in both.
//
// - Depth: tested against the opaque surfaces, not written.
// - Blending: premultiplied, ONE and INV_SRC_ALPHA. As in the rules of glTF for BLEND, alpha is coverage: it multiplies
//   all the light of the surface, also its reflections. Refraction is of the Ticket 13.7.
// - A two-sided one is drawn twice, back faces first, so that a convex object is right.
//
// Its shader needs a sampler more than those of SceneBindings, 11 in all: MoltenVK allows 16.
//
// Ownership: SceneRenderer. Threads: the Render Thread.
class ForwardPass
{
public:
    // nullptr, with the reason logged, if something could not be created. It blocks until the pipelines are ready.
    static std::unique_ptr<ForwardPass> Create(const RendererContext& context, const SceneBindings& bindings);

    ForwardPass(const ForwardPass&) = delete;
    ForwardPass& operator=(const ForwardPass&) = delete;

    // At most once for each graph. Without draws it declares nothing. inputs: those of LightingPass, with the grid.
    // draws and meshes must not change until the graph has been executed.
    void AddPass(rendercore::RenderGraph& graph, const GBuffer& gbuffer, const MeshTables& meshes,
                 const SceneBufferIds& sceneBuffers, const LightingInputs& inputs,
                 std::span<const TranslucentDraw> draws);

private:
    // By whether the faces that are drawn are the back ones and whether the instance is mirrored: the culling and the
    // front faces are of the pipeline.
    static constexpr std::uint32_t kPipelineCount = 4;

    ForwardPass(const RendererContext& context, const SceneBindings& bindings) noexcept;

    const RendererContext& m_context;
    const SceneBindings& m_bindings;
    nvrhi::BufferHandle m_lightingBuffer; // Volatile, LightingConstants.
    nvrhi::BufferHandle m_environmentBuffer; // Volatile, EnvironmentConstants.
    nvrhi::SamplerHandle m_linearClamp;
    // Slots from SceneBindings::kFirstPassSlot on, and the push constants. Its set comes from the BindingSetCache.
    nvrhi::BindingLayoutHandle m_layout;
    std::array<rendercore::GraphicsPipelineId, kPipelineCount> m_pipelines{};
    // Until the graph is executed.
    LightingConstants m_lighting;
    EnvironmentConstants m_environment;
};

} // namespace reality::renderer
