#pragma once

#include <RealityRenderCore/RDG/RdgTextureId.h>

#include <nvrhi/nvrhi.h>

#include <memory>
#include <span>

namespace reality::rendercore
{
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

struct ImGuiImage;
struct ImGuiProxy;

// Draws Dear ImGui over an image. Independent of SceneRenderer: it needs no scene nor camera.
//
//   tables.BeginFrame(frames); pipelines.Update();
//   imguiRenderer.ApplyTextures(proxy.imgui);             // Always, also if nothing will be drawn.
//   if (swapchain.BeginFrame(size) == SwapchainStatus::Ready)
//   {
//       ... SceneRenderer::AddPasses, AddUiPass, capture of the frame ...
//       imguiRenderer.AddPass(graph, proxy.imgui, screen); // The last one: on top of everything.
//   }
//
// Images of the engine, which a window of Dear ImGui shows with the ids of engine::ImGuiImages:
//
//   images.clear();
//   images.push_back({.id = proxy.viewportImage, .texture = sceneColor, .isOpaque = true});
//   for (const ImGuiAssetImage& image : proxy.imgui.assets)
//   {
//       images.push_back({.id = image.id, .asset = sceneRenderer.FindTexture(image.asset)});
//   }
//   imguiRenderer.AddPass(graph, proxy.imgui, screen, images);
//
// Unlit, without depth and with one sampler, linear and clamp. The vertices and indices are read from structured buffers
// and the textures through BindlessTables. The colors of Dear ImGui are in sRGB: the shader makes them linear. The
// hardware blends in linear space if the output is sRGB, so what is translucent looks a bit lighter than in other
// applications; in any other format, with the encoded values.
//
// Ownership: whoever renders, one for each ImGuiSession. It owns the GPU textures.
// Lifetime: everything given to Create must outlive it. It must live until the graph has been executed.
// Threads: the Render Thread, or the one that submits to the Device where there is none.
class ImGuiRenderer
{
public:
    // nullptr, with the reason logged, if something could not be created. It blocks until the pipeline is ready.
    // outputFormat: of the texture that AddPass writes. See SceneRenderer::Create.
    static std::unique_ptr<ImGuiRenderer> Create(rhi::Device& device, rendercore::PipelineLibrary& pipelines,
                                                 rhi::BindlessTables& tables, rhi::SamplerCache& samplers,
                                                 nvrhi::Format outputFormat);
    ~ImGuiRenderer(); // Releases the textures. What was submitted may still use them.

    ImGuiRenderer(const ImGuiRenderer&) = delete;
    ImGuiRenderer& operator=(const ImGuiRenderer&) = delete;

    // Creates, writes and releases the textures, and submits the copies. Exactly once for each frame of the
    // RenderThread, before AddPass. Nothing is submitted in the frames without changes.
    //
    // A texture that cannot be created is logged and counts as missing. false, with the reason logged, only if the
    // copies could not be submitted.
    bool ApplyTextures(const ImGuiProxy& proxy);

    // Declares the passes that draw over the whole of output, whose contents are kept: something must have written it
    // before. At most once for each graph. Nothing is declared if there is nothing to draw.
    //
    // If output does not have the size of the window that the proxy was made for, it is scaled. Draws whose texture is
    // missing are left out. proxy must live until the graph has been executed.
    //
    // images: what the external ids show in this frame, each one once (asserted). They are copied. The pass reads those
    // that are seen, and only those, so what the graph does for an image that nobody sees is culled. None can be output.
    // A draw whose external id is not here, or whose image cannot be shown, is left out, and logged once for each id.
    void AddPass(rendercore::RenderGraph& graph, const ImGuiProxy& proxy, rendercore::RdgTextureId output,
                 std::span<const ImGuiImage> images = {});

private:
    struct Impl;
    explicit ImGuiRenderer(std::unique_ptr<Impl> impl) noexcept;

    std::unique_ptr<Impl> m_impl;
};

} // namespace reality::renderer
