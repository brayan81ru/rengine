#pragma once

#include <nvrhi/nvrhi.h>

#include <memory>

namespace reality::rendercore
{
class PipelineLibrary;
}

namespace reality::renderer
{
class SceneRenderer;
}

namespace reality::rhi
{
class Device;
class FramesInFlight;
}

namespace reality::engine
{

class OffscreenImageExchange;
struct OffscreenViewProxy;

// Draws an OffscreenViewProxy with a view of its own of the renderer of the frame (SceneRenderer::CreateView), so it shows an
// asset exactly as the game does and shares its GPU resources and pipelines. It neither disturbs the history of the scene nor
// appears in its GPU times: it has its own graph, executor and command list, without a RdgGpuTimer.
//
// The image of a request is copied when these are true at once: OffscreenViewProxy::m_isComplete, no pipeline is pending, and
// the view has drawn r.OffscreenView.SettleFrames frames since then. It is published some frames later, when the GPU has
// finished, without waiting for it. Until the client changes the request, nothing else is drawn for it.
//
// A view has shadow maps of its own, of full size. So it is created with the first request, which a game never makes, and
// released after r.OffscreenView.RetainedFrames frames without any. Creating it again compiles nothing, and takes a frame of
// its own, before the first one that draws.
//
// CVars:
// - r.OffscreenView.SettleFrames: frames that a complete scene is drawn before the copy, for the shadows, the filtered sky
//   and the occlusion. Defaults to 4, at least 1. A texture or a UI alone needs only one.
// - r.OffscreenView.RetainedFrames: defaults to 120, at least 1.
//
// Ownership: FrameRenderer, which creates it always; empty, it has nothing in the GPU. What it receives must outlive it.
// Threads: that of FrameRenderer.
class OffscreenView
{
public:
    // scene: the renderer of the frame. colorFormat: its output format, so that no pipeline is compiled: RGBA8 or BGRA8 in
    // sRGB. With another one, such as that of HDR, every request fails.
    OffscreenView(rhi::Device& device, rendercore::PipelineLibrary& pipelines, renderer::SceneRenderer& scene,
                  nvrhi::Format colorFormat, OffscreenImageExchange& images);
    ~OffscreenView();

    OffscreenView(const OffscreenView&) = delete;
    OffscreenView& operator=(const OffscreenView&) = delete;

    // After every successful FramesInFlight::Begin, with FrameRenderer::BeginFrame. Publishes the image that is ready.
    void BeginFrame(const rhi::FramesInFlight& frames);

    // Records and executes. In each frame that is drawn, also without a request, after SceneRenderer::ApplyAssets and before
    // the frame itself, whose graph must not be under construction. A failure is logged and published as an empty image;
    // it never makes the frame fail.
    void Draw(const OffscreenViewProxy& proxy);

    // Whether there is a view, for the tests.
    bool IsCreated() const noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace reality::engine
