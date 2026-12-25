#pragma once

#include <RealityCore/Material/GeneratedMaterialShader.h>
#include <RealityCore/Formats/AssetId.h>
#include <RealityRenderCore/RDG/RdgTextureId.h>
#include <RealityRenderer/Renderer/SceneRendererStats.h>

#include <nvrhi/nvrhi.h>

#include <cstdint>
#include <memory>
#include <span>

namespace reality::core
{
class MaterialShaderRegistry;
struct MaterialProgramRef;
}

namespace reality::rendercore
{
class GeneratedShaderSource;
class PipelineLibrary;
class RenderGraph;
}

namespace reality::rhi
{
class BindlessTables;
class Device;
class SamplerCache;
}

namespace reality::renderer
{

class SharedRenderResources;
struct SceneAssetUpdates;
struct SceneProxy;
struct TexturePreviewProxy;
struct UiProxy;

// Draws a scene with deferred shading: declares its passes in the graph of whoever owns the frame, which may have
// others before and after.
//
//   tables.BeginFrame(frames); pipelines.Update();
//   sceneRenderer.ApplyAssets(proxy.assets);              // Always, also if nothing will be drawn.
//   if (swapchain.BeginFrame(size) == SwapchainStatus::Ready)
//   {
//       graph.Reset();
//       const RdgTextureId screen = graph.ImportTexture("Screen", *swapchain.GetBackBuffer());
//       if (!sceneRenderer.AddPasses(graph, proxy, screen)) { ... clear the screen in a pass ... }
//       sceneRenderer.AddUiPass(graph, proxy.ui, screen);   // Last: on top of everything.
//       ... compile, execute, present ...
//   }
//
// Order: upload of the frame, culling, depth prepass, with occlusion the HZB, the culling of what the first one deferred
// and its depth, G-buffer, shadow maps of the Sun and their mask, grid of lights, lighting, sky, translucent surfaces, tone
// mapping, outline of the selection and debug draw. The last two write colors of the screen, so also over the views of
// r.Debug.View. Depth is reversed and infinite, see CameraProxy. Colors are multiplied by the exposure before they are
// written, as in Filament, so that they fit in 16-bit floats.
//
// Materials that blend are drawn over the opaque ones with the same light, from the farthest submesh to the nearest: see
// ForwardPass and TranslucentDrawList, in this module. They write no depth, hide nothing and are not in the views of
// r.Debug.View, nor in the outline of the selection.
//
// SceneProxy::view may replace r.Mesh.Lod and r.Debug.View in a frame, without changing them.
//
// CVars, read by every AddPasses:
// - r.Debug.View: a SceneDebugView as an integer, clamped to the valid range. Defaults to None. DevelopmentOnly.
// - r.Pipelines.HideUnready: does not draw the objects whose material is still being compiled, instead of drawing them in
//   grey. Defaults to false.
// - r.Tonemap.Mode: a TonemapMode as an integer, clamped to the valid range. Defaults to PbrNeutral.
// - r.Tonemap.Dither: mixes the two nearest codes of the screen with a fixed pattern of one code, so that smooth
//   gradients show no bands. Without effect if the output is not of 8 or 10 bits. Defaults to true.
// - r.Mesh.Lod: level of detail of every mesh, 0 is the most detailed; clamped to those that it has. Defaults to -1:
//   the least detailed one whose error is acceptable, by r.Mesh.MaxErrorPixels.
// - r.Mesh.MaxErrorPixels: error on the screen, in pixels, that a mesh may have because of its level of detail. Smaller
//   is more detailed. Limited to [0.1, 100]. Defaults to 1.
// - r.Culling.Frustum: does not draw what is outside of the view. Defaults to true.
// - r.Culling.Occlusion: does not draw what is completely hidden behind other objects. The image is the same. Without
//   effect with r.Culling.OnCpu. Defaults to true.
// - r.Culling.OnCpu: chooses what is drawn in the CPU and not in compute shaders, to compare. The image is the same.
//   Defaults to false. DevelopmentOnly.
// - r.ForwardPlus.Lights: draws the light of SceneProxy::punctualLights. Defaults to true.
// - r.ForwardPlus.Translucents: draws the materials that blend. Defaults to true.
// - r.ForwardPlus.TileSize, .Slices, .MaxDistance: the shape of the grid of lights, which only changes the time. See
//   LightGridSettings, in this module.
// - r.Shadows.*: the shadow of the Sun, see CascadeSettings, ShadowFilterSettings and ShadowBiasSettings, in this
//   module, and docs/architecture/shadows.md. One of the directional lights has it: the brightest of those that cast
//   shadows. r.Shadows.Enabled turns it off.
// - r.RayTracing.Enabled: builds the acceleration structures of the scene, see RayTracingScene, in this module, and
//   docs/architecture/raytracing.md. StartupOnly. Nothing traces them yet, and the image is the same. Defaults to false.
// - r.Environment.*: see EnvironmentMaps, in this module.
// - r.Outline.Thickness: pixels of the outline of MeshProxy::isSelected, limited to [0, 64]; 0 disables it. Defaults
//   to 3.
// - r.Outline.Color, r.Outline.OccludedColor: where the selected object is visible and where something hides it. See
//   core::ColorText; if it is not valid, the default one. Default to "#FFA000FF" and "#FFA00060".
// - r.DebugDraw.Enabled: draws SceneProxy::debugDraw. Defaults to true.
// - r.DebugDraw.OccludedOpacity: for core::DebugDepthMode::Dimmed, limited to [0, 1]. Defaults to 0.25.
// - r.DebugDraw.DepthBias: how much further than its depth something must be to hide a debug primitive, as a fraction
//   of its distance, so that those on a surface are visible. Limited to [0, 0.1]. Defaults to 0.002.
//
// Several views in a frame, of the same scene or of others with assets of the same ApplyAssets: one SceneRenderer for each
// view, the first one from Create and the others from CreateView. They have in common the meshes, textures and materials
// in the GPU, their BLAS and the pipelines. Each one keeps what depends on what it draws: its objects, TLAS, HZB, shadow
// maps, filtered environment and history, so none sees what the others did. They can declare their passes in the same graph,
// or in several of the frame.
//
//   auto preview = sceneRenderer->CreateView(format);
//   ... in each frame ...
//   sceneRenderer->ApplyAssets(updates);           // Only once, in any of them, with the assets of all the views.
//   sceneRenderer->AddPasses(graph, proxy, screen);
//   preview->AddPasses(graph, previewProxy, image);
//
// Ownership: whoever renders. All its views own the resources in common, so they can be destroyed in any order.
// Lifetime: everything given to Create must outlive it. The passes use it and not the proxy, so it must live, without
// another AddPasses, until the graph has been executed.
// Threads: the Render Thread, or the one that submits to the Device where there is none.
class SceneRenderer
{
public:
    // nullptr, with the reason logged, if something could not be created: a shader, a format. It requests its pipelines
    // without waiting: with a library that has workers, nothing else may be called until FinishCreation, except Prewarm.
    // Without workers they are ready, or it is nullptr, and FinishCreation is not needed.
    //
    // What has something else to show instead is not PipelineUrgency::Required: a material shader is drawn in grey or not at
    // all, see r.Pipelines.HideUnready, the Sun has its cascades without rays, the clusters have an index buffer without mesh
    // shaders, and the debug views, the final image.
    // registry: the material shaders that the scene can use. Frozen, and with those of core::CoreMaterialShaders. A
    // shader base with core::ShaderBaseDesc::m_hasCustomData is not supported yet: nullptr.
    // generated: where it leaves the shaders that come inside of the materials (core::GeneratedMaterialShader). It must be
    // the source of the ShaderLibrary of pipelines.
    // outputFormat: of the texture that AddPasses writes, such as Swapchain::GetFormat. sRGB formats are written with
    // linear values; for any other, the shader applies the curve of sRGB.
    // hasTools: there will be a selection and debug draw from the start, as in the editor. Otherwise the pipelines of the
    // outline and of the debug draw are only requested when something uses them, and it appears some frames later.
    static std::unique_ptr<SceneRenderer> Create(rhi::Device& device, rendercore::PipelineLibrary& pipelines,
                                                 rhi::BindlessTables& tables, rhi::SamplerCache& samplers,
                                                 const core::MaterialShaderRegistry& registry,
                                                 rendercore::GeneratedShaderSource& generated,
                                                 nvrhi::Format outputFormat, bool hasTools = true);
    ~SceneRenderer();

    // Another view with the same assets, already loaded or not. nullptr, with the reason logged, as Create. Not between the
    // AddPasses of another one and the execution of its graph.
    //
    // Before its first AddPasses, FinishCreation, as in Create: with the output format of a view that has finished its creation
    // there is no pipeline to wait for. The outline and the debug draw are as without hasTools.
    //
    // Its shadow maps are as large as those of any other view: destroy it if it is not going to be used for some time.
    std::unique_ptr<SceneRenderer> CreateView(nvrhi::Format outputFormat);

    SceneRenderer(const SceneRenderer&) = delete;
    SceneRenderer& operator=(const SceneRenderer&) = delete;

    // Once, when the Required group of PipelineLibrary::GetProgress has finished (asserted). false, with the reason logged, if
    // one of its pipelines failed: it cannot draw, and must be destroyed.
    bool FinishCreation();

    // Requests the pipelines of the materials that the game is going to use, as PipelineUrgency::Predicted. Those that do not
    // exist are logged and skipped.
    // generated: the shaders of the material graphs that the list names, which are added to the source given to Create.
    void Prewarm(std::span<const core::MaterialProgramRef> programs,
                 std::span<const core::GeneratedMaterialShader> generated = {});

    // The programs that materials asked for and Prewarm had not named, to record them. Valid until the next ApplyAssets.
    std::span<const core::MaterialProgramRef> GetUnforeseenPrograms() const noexcept;

    // Creates and releases the GPU resources of the assets, with the rules of SceneAssetUpdates, and submits the
    // copies. Exactly once for each frame of the RenderThread, in one of the views and for all of them, after
    // PipelineLibrary::Update and before any AddPasses. It keeps no
    // handle: the files may leave the memory as soon as the proxy is cleared.
    //
    // A material that is released and loaded in the same call is drawn as it was until the pipelines of the new one are
    // ready, or one of them fails.
    //
    // An asset that cannot be created is logged and counts as missing: the mesh is not drawn, the material is the
    // default one, and the texture is as if the material did not have it.
    //
    // false, with the reason logged, only if the copies could not be submitted.
    bool ApplyAssets(const SceneAssetUpdates& updates);

    // Declares the passes that draw the scene in the whole of output. At most once for each frame. The image has the
    // size of CameraProxy::extent and is scaled if output has another one, which only happens while a window changes.
    //
    // output: a 2D texture of the graph, with the format given to Create. Its contents are discarded.
    //
    // false, and nothing is declared, if the scene has no camera: whoever calls must write output.
    bool AddPasses(rendercore::RenderGraph& graph, const SceneProxy& scene, rendercore::RdgTextureId output);

    // Declares the pass that shows a texture of ApplyAssets in the whole of output, instead of the scene: not in the same
    // graph as AddPasses of this same view. output: as there. Only with the background while its pipeline is not ready, which is requested
    // the first time. The next AddPasses uses nothing of the scenes that were drawn before, and GetStats does not change.
    void AddTexturePreviewPass(rendercore::RenderGraph& graph, const TexturePreviewProxy& preview,
                               rendercore::RdgTextureId output);

    // The next AddPasses uses nothing of the previous ones, as with another SceneViewSettings::key: it draws another scene.
    void DropHistory() noexcept;

    // Declares the pass that draws in 2D over output, whose contents are kept: something must have written it before.
    // After AddPasses, whatever it returned, or without it, because this needs no camera. At most once for each graph.
    // Nothing is declared if there is nothing to draw.
    //
    // The textures are those of ApplyAssets. A quad whose texture is missing, or is not 2D, is not drawn. ui must live
    // until the graph has been executed.
    void AddUiPass(rendercore::RenderGraph& graph, const UiProxy& ui, rendercore::RdgTextureId output);

    // A texture of ApplyAssets, to show it in a tool: see ImGuiImage::asset. nullptr if it is not there. Valid until the
    // next ApplyAssets.
    nvrhi::ITexture* FindTexture(core::AssetId id) const noexcept;

    const SceneRendererStats& GetStats() const noexcept;

private:
    struct Impl;
    static std::unique_ptr<SceneRenderer> CreateFrom(std::shared_ptr<SharedRenderResources> shared,
                                                     nvrhi::Format outputFormat, bool hasTools);
    explicit SceneRenderer(std::unique_ptr<Impl> impl) noexcept;

    bool HasFailedPipelines() const; // It logs them.

    std::unique_ptr<Impl> m_impl;
};

} // namespace reality::renderer
