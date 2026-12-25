#pragma once

#include <RealityRHI/Platform/Extent2D.h>
#include <RealityRenderCore/RDG/RdgTextureId.h>

#include <nvrhi/nvrhi.h>

namespace reality::rendercore
{
class RenderGraph;
}

namespace reality::rhi
{
class Device;
}

namespace reality::renderer
{

// The textures between the geometry passes and the lighting, transient in the graph of a frame. 16 bytes per pixel,
// with the depth, plus the color of the scene. Written by Shaders/GBuffer/GBuffer.hlsli, which has the same table.
//
//   Texture     Format          r            g            b             a
//   baseColor   SRGBA8_UNORM    base color, linear in the shader         occlusion
//   normal      RG16_UNORM      octahedral normal * 0.5 + 0.5
//   surface     RGBA8_UNORM     roughness    metallic     reflectance   shading model / 255
//   depth       D32             reversed and infinite: 0 where there is no geometry, and there the rest is undefined
//   sceneColor  RGBA16_FLOAT    luminance with the exposure              1
//   velocity    RGBA16_FLOAT    motion since the previous frame          previous depth, m
//
// Velocity: see Shaders/Material/Velocity.hlsli. It is not cleared: without geometry it is undefined.
//
// The shading model is the one of MaterialPrograms::GetShadingModel: how LightingPass lights the pixel, and what metallic
// and reflectance mean. Everything is as in the material: roughness is perceptual and has no minimum yet. The normal is
// the one of shading, in world space, already flipped in back faces. The geometry pass writes the emission in
// sceneColor, and lighting adds.
//
// Not R11G11B10_FLOAT for sceneColor: its steps, of up to 3 %, are larger than the error allowed in the furnace test.
//
// Sources: Pesce, "The Compact G-Buffer", and Lagarde and de Rousiers, "Moving Frostbite to PBR", SIGGRAPH 2014, for
// the parameters that are stored; Cigolle et al., JCGT 3(2), 2014, for the normal.
struct GBuffer
{
    static constexpr nvrhi::Format kBaseColorFormat = nvrhi::Format::SRGBA8_UNORM;
    static constexpr nvrhi::Format kNormalFormat = nvrhi::Format::RG16_UNORM;
    static constexpr nvrhi::Format kSurfaceFormat = nvrhi::Format::RGBA8_UNORM;
    static constexpr nvrhi::Format kDepthFormat = nvrhi::Format::D32;
    static constexpr nvrhi::Format kSceneColorFormat = nvrhi::Format::RGBA16_FLOAT;
    static constexpr nvrhi::Format kVelocityFormat = nvrhi::Format::RGBA16_FLOAT;

    rendercore::RdgTextureId baseColor = rendercore::RdgTextureId::Invalid;
    rendercore::RdgTextureId normal = rendercore::RdgTextureId::Invalid;
    rendercore::RdgTextureId surface = rendercore::RdgTextureId::Invalid;
    rendercore::RdgTextureId depth = rendercore::RdgTextureId::Invalid;
    rendercore::RdgTextureId sceneColor = rendercore::RdgTextureId::Invalid;
    rendercore::RdgTextureId velocity = rendercore::RdgTextureId::Invalid;

    rhi::Extent2D extent; // Of all of them, in pixels.

    static GBuffer Create(rendercore::RenderGraph& graph, rhi::Extent2D extent);

    // Targets of the pass that fills it, for pipelines. In the order of SV_Target: baseColor, normal, surface,
    // sceneColor and velocity.
    static nvrhi::FramebufferInfo GetFramebufferInfo();

    // Whether the device can draw to and sample every format. false, with the missing ones logged. Vulkan does not
    // require RG16_UNORM as a target, but every GPU that the engine accepts is expected to have it.
    static bool IsSupported(const rhi::Device& device);
};

} // namespace reality::renderer
