#pragma once

#include "Environment/EnvironmentTextures.h"
#include "ForwardPlus/LightGridView.h"

#include <RealityRenderCore/RDG/RdgTextureId.h>

#include <nvrhi/nvrhi.h>

#include <cstdint>

namespace reality::rendercore
{
class RdgPassBuilder;
class RdgPassContext;
}

namespace reality::renderer
{

struct LightingInputs;
struct RendererContext;

// The bindings of Shaders/Lighting/SurfaceLighting.hlsli, which LightingPass and ForwardPass share. From the first slot
// that each one gives:
//
//   0  ConstantBuffer<LightingConstants>
//   1  ConstantBuffer<EnvironmentConstants>
//   2  ConstantBuffer<LightGridConstants>
//   3  Texture2D                             of DfgLut
//   4  TextureCube                           specular of EnvironmentMaps
//   5  StructuredBuffer<float4>              irradiance of EnvironmentMaps
//   6  StructuredBuffer<PunctualLightData>
//   7  StructuredBuffer<uint>                cells of LightGrid
//   8  SamplerState                          linear, clamped
//
// Stateless. Threads: the Render Thread.
class LightingBindings
{
public:
    static constexpr std::uint32_t kSlotCount = 9;

    // What each pass has of its own.
    struct Resources
    {
        nvrhi::BufferHandle lighting; // Volatile, LightingConstants.
        nvrhi::BufferHandle environment; // Volatile, EnvironmentConstants.
        nvrhi::SamplerHandle linearClamp;

        bool IsValid() const noexcept { return lighting && environment && linearClamp; }
    };

    // What comes from the graph.
    struct Inputs
    {
        rendercore::RdgTextureId dfg = rendercore::RdgTextureId::Invalid;
        EnvironmentTextures environment;
        LightGridView lightGrid;
    };

    LightingBindings() = delete;

    // Not valid, with the reason logged, if something could not be created.
    static Resources CreateResources(const RendererContext& context);

    static void AddLayoutItems(nvrhi::BindingLayoutDesc& desc, std::uint32_t firstSlot);

    // Everything in inputs must be valid (asserted).
    static Inputs DeclareReads(rendercore::RdgPassBuilder& pass, const LightingInputs& inputs);

    static void AddSetItems(nvrhi::BindingSetDesc& desc, std::uint32_t firstSlot,
                            const rendercore::RdgPassContext& context, const Resources& resources, const Inputs& inputs);
};

} // namespace reality::renderer
