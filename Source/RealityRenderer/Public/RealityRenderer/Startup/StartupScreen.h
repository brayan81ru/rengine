#pragma once

#include <RealityRenderCore/RDG/RdgTextureId.h>

#include <nvrhi/nvrhi.h>

#include <memory>

namespace reality::rendercore
{
class PipelineLibrary;
class RenderGraph;
}

namespace reality::rhi
{
class Device;
}

namespace reality::renderer
{

struct StartupScreenProxy;

// A background, a logo and a progress bar, with the look that StartupScreenStyle says, while the pipelines of the renderer
// are created. It uses one small pipeline of its own, without assets of its own, vertex buffers nor bindless tables, so it
// can be shown almost at once and before SceneRenderer works.
//
// Ownership: engine::FrameRenderer, which may destroy it when the start finishes. The Device and the library must outlive
// it.
// Threads: the one that records the frame.
class StartupScreen
{
public:
    // Blocks while it creates its pipeline. nullptr, with the reason logged: the start goes on without a screen.
    static std::unique_ptr<StartupScreen> Create(rhi::Device& device, rendercore::PipelineLibrary& pipelines,
                                                 nvrhi::Format outputFormat);
    ~StartupScreen();

    StartupScreen(const StartupScreen&) = delete;
    StartupScreen& operator=(const StartupScreen&) = delete;

    // Writes the whole output, of outputFormat. The proxy is copied.
    void AddPass(rendercore::RenderGraph& graph, const StartupScreenProxy& proxy, rendercore::RdgTextureId output);

private:
    struct Impl;
    explicit StartupScreen(std::unique_ptr<Impl> impl) noexcept;

    std::unique_ptr<Impl> m_impl;
};

} // namespace reality::renderer
