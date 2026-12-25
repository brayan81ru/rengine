#include <RealityEngine/Application/OffscreenView.h>

#include "Scene/SceneLog.h"

#include <RealityCore/CVar/CVar.h>
#include <RealityCore/CVar/CVarRange.h>
#include <RealityCore/Log/Log.h>
#include <RealityEngine/Application/OffscreenImage.h>
#include <RealityEngine/Application/OffscreenImageExchange.h>
#include <RealityEngine/Application/OffscreenViewProxy.h>
#include <RealityRHI/Device/Device.h>
#include <RealityRHI/Device/DeviceCaps.h>
#include <RealityRHI/Resources/TextureReadback.h>
#include <RealityRenderCore/RDG/RdgCompileOptions.h>
#include <RealityRenderCore/RDG/RdgCompiledGraph.h>
#include <RealityRenderCore/RDG/RdgCompiler.h>
#include <RealityRenderCore/RDG/RdgExecutor.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderCore/RDG/RenderGraph.h>
#include <RealityRenderCore/Shaders/PipelineLibrary.h>
#include <RealityRenderCore/Shaders/PipelineUrgency.h>
#include <RealityRenderCore/Transient/TransientResourcePool.h>
#include <RealityRenderer/Renderer/SceneRenderer.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <utility>
#include <vector>

namespace reality::engine
{
namespace
{

core::CVar<std::int32_t> CVarSettleFrames(
    "r.OffscreenView.SettleFrames", 4,
    "Frames that a complete scene is drawn out of sight before its image is copied, such as for a thumbnail.",
    core::CVarFlags::None, {.m_min = 1.0, .m_unit = "frames"});
core::CVar<std::int32_t> CVarRetainedFrames(
    "r.OffscreenView.RetainedFrames", 120,
    "Frames without anything to draw out of sight after which that view, with its shadow maps, is released.",
    core::CVarFlags::None, {.m_min = 1.0, .m_unit = "frames"});

// Exchanges red and blue if the format has them so, and makes the image opaque.
void ConvertToRgba(std::vector<std::byte>& texels, nvrhi::Format format) noexcept
{
    const bool isBgra = format == nvrhi::Format::SBGRA8_UNORM;
    for (std::size_t i = 0; i + 4 <= texels.size(); i += 4)
    {
        if (isBgra)
        {
            std::swap(texels[i], texels[i + 2]);
        }
        texels[i + 3] = std::byte{255};
    }
}

} // namespace

struct OffscreenView::Impl
{
    // What exists only while there are requests.
    struct Resources
    {
        explicit Resources(rhi::Device& device)
            : transients(device)
            , executor(device, transients)
        {
        }

        rendercore::TransientResourcePool transients; // Of its own, so that the memory of the frame is as without it.
        rendercore::RdgExecutor executor;
        rendercore::RdgCompiler compiler;
        rendercore::RdgCompiledGraph compiled;
        nvrhi::CommandListHandle commands;
        nvrhi::TextureHandle target;
        std::unique_ptr<renderer::SceneRenderer> view;
        rendercore::RenderGraph graph; // Its passes refer to the view.
        bool isViewReady = false; // FinishCreation has been called.
    };

    enum class Step : std::uint8_t
    {
        Done,
        Waiting, // For a later frame.
        Failed, // With the reason logged.
    };

    Impl(rhi::Device& usedDevice, rendercore::PipelineLibrary& usedPipelines, renderer::SceneRenderer& usedScene,
         nvrhi::Format format, OffscreenImageExchange& usedImages) noexcept
        : device(usedDevice)
        , pipelines(usedPipelines)
        , scene(usedScene)
        , colorFormat(format)
        , images(usedImages)
    {
    }

    void Start(std::uint64_t newRequest);
    void Fail(rhi::Extent2D extent);
    void CountIdleFrame();
    Step Prepare(rhi::Extent2D extent);
    Step PrepareTarget(rhi::Extent2D extent);
    Step DrawRequest(const OffscreenViewProxy& proxy);
    void DeclareCopy(rendercore::RdgTextureId output);

    rhi::Device& device;
    rendercore::PipelineLibrary& pipelines;
    renderer::SceneRenderer& scene;
    nvrhi::Format colorFormat;
    OffscreenImageExchange& images;

    std::unique_ptr<Resources> resources;
    std::unique_ptr<rhi::TextureReadback> readback; // It may outlive resources, until its copy arrives.
    std::uint64_t request = 0; // The last one that was not 0.
    rhi::Extent2D copiedExtent{};
    std::int32_t settledFrames = 0; // Drawn with everything there, one after another.
    std::int32_t idleFrames = 0;
    bool isFinished = false; // Nothing else to draw for request: copied, or failed.
    bool isRecorded = false; // Within DrawRequest.
    bool isCopying = false; // The GPU may still be working on the image of request.
};

void OffscreenView::Impl::Start(std::uint64_t newRequest)
{
    request = newRequest;
    settledFrames = 0;
    isFinished = false;
    if (isCopying)
    {
        readback->Reset();
        isCopying = false;
    }
    if (resources && resources->view)
    {
        resources->view->DropHistory(); // It is of another asset.
    }
}

void OffscreenView::Impl::Fail(rhi::Extent2D extent)
{
    isFinished = true;
    images.Publish({.m_request = request, .m_extent = extent});
}

void OffscreenView::Impl::CountIdleFrame()
{
    settledFrames = 0;
    if (!resources || ++idleFrames < std::max(CVarRetainedFrames.Get(), 1))
    {
        return;
    }
    // The command lists keep alive what the GPU still uses.
    resources.reset();
    if (!isCopying)
    {
        readback.reset();
    }
}

OffscreenView::Impl::Step OffscreenView::Impl::PrepareTarget(rhi::Extent2D extent)
{
    nvrhi::TextureHandle& target = resources->target;
    if (target && target->getDesc().width == extent.width && target->getDesc().height == extent.height)
    {
        return Step::Done;
    }
    resources->executor.ReleaseFramebuffers();
    nvrhi::TextureDesc desc;
    desc.width = extent.width;
    desc.height = extent.height;
    desc.format = colorFormat;
    desc.isRenderTarget = true;
    desc.debugName = "Offscreen view";
    desc.enableAutomaticStateTracking(nvrhi::ResourceStates::RenderTarget);
    target = device.GetNvrhi().createTexture(desc);
    if (!target)
    {
        REALITY_LOG(LogScene, Error, "Offscreen view: no memory for an image of {}x{}", extent.width, extent.height);
        return Step::Failed;
    }
    return Step::Done;
}

OffscreenView::Impl::Step OffscreenView::Impl::Prepare(rhi::Extent2D extent)
{
    if (colorFormat != nvrhi::Format::SRGBA8_UNORM && colorFormat != nvrhi::Format::SBGRA8_UNORM)
    {
        REALITY_LOG(LogScene, Error, "Offscreen view: the output format {} is not of 8 bits in sRGB",
                    nvrhi::getFormatInfo(colorFormat).name);
        return Step::Failed;
    }
    const std::uint32_t maxSize = device.GetCaps().maxTextureSize2D;
    if (extent.IsEmpty() || extent.width > maxSize || extent.height > maxSize)
    {
        REALITY_LOG(LogScene, Error, "Offscreen view: an image of {}x{} is not possible", extent.width, extent.height);
        return Step::Failed;
    }
    if (!resources)
    {
        resources = std::make_unique<Resources>(device);
        resources->commands = device.GetNvrhi().createCommandList();
        resources->view = scene.CreateView(colorFormat);
        if (!resources->commands || !resources->view)
        {
            resources.reset();
            REALITY_LOG(LogScene, Error, "Offscreen view: the view could not be created");
            return Step::Failed;
        }
        // The first image also allocates: in another frame, so that neither of the two takes long.
        return Step::Waiting;
    }
    if (!resources->isViewReady)
    {
        // Already so, unless the pipelines are being created again.
        if (!pipelines.GetProgress().Get(rendercore::PipelineUrgency::Required).IsFinished())
        {
            return Step::Waiting;
        }
        if (!resources->view->FinishCreation())
        {
            resources.reset();
            return Step::Failed;
        }
        resources->isViewReady = true;
    }
    if (!readback)
    {
        readback = std::make_unique<rhi::TextureReadback>(device, "Offscreen view");
    }
    return PrepareTarget(extent);
}

void OffscreenView::Impl::DeclareCopy(rendercore::RdgTextureId output)
{
    isRecorded = false;
    rendercore::RdgPassBuilder pass = resources->graph.AddPass("Offscreen.Copy", rendercore::RdgPassKind::Copy);
    pass.Flags(rendercore::RdgPassFlags::NeverCull);
    pass.Read(output, rendercore::RdgAccess::CopyRead);
    pass.Execute([this, output](const rendercore::RdgPassContext& context) {
        isRecorded = readback->Record(context.GetCommandList(), context.GetTexture(output));
    });
}

OffscreenView::Impl::Step OffscreenView::Impl::DrawRequest(const OffscreenViewProxy& proxy)
{
    const Step prepared = Prepare(proxy.m_extent);
    if (prepared != Step::Done)
    {
        return prepared;
    }
    Resources& used = *resources;
    used.graph.Reset();
    const rendercore::RdgTextureId output = used.graph.ImportTexture("Offscreen view", *used.target);
    bool isScene = false;
    if (proxy.m_texture)
    {
        used.view->AddTexturePreviewPass(used.graph, *proxy.m_texture, output);
    }
    else
    {
        isScene = used.view->AddPasses(used.graph, proxy.m_scene, output);
        if (!isScene)
        {
            used.graph.AddPass("Offscreen.NoCamera", rendercore::RdgPassKind::Raster)
                .Color({.texture = output,
                        .load = rendercore::RdgLoad::Clear,
                        .clearColor = nvrhi::Color(0.0f, 0.0f, 0.0f, 1.0f)})
                .Execute([](const rendercore::RdgPassContext&) {});
        }
        used.view->AddUiPass(used.graph, proxy.m_scene.ui, output);
    }

    // After the passes, which may have just asked for their pipelines.
    const bool isComplete = proxy.m_isComplete && pipelines.GetStats().pendingCount == 0;
    settledFrames = isComplete ? settledFrames + 1 : 0;
    const std::int32_t neededFrames = isScene ? std::max(CVarSettleFrames.Get(), 1) : 1;
    const bool isLast = settledFrames >= neededFrames;
    if (isLast)
    {
        DeclareCopy(output);
    }

    used.compiler.Compile(used.graph, rendercore::RdgCompileOptions::FromCVars(), used.compiled);
    used.commands->open();
    const bool isDrawn = used.executor.Execute(used.graph, used.compiled, *used.commands);
    used.commands->close();
    device.GetNvrhi().executeCommandList(used.commands);
    if (isLast && isRecorded)
    {
        readback->MarkSubmitted(nvrhi::CommandQueue::Graphics);
        isRecorded = false;
        isCopying = true;
        isFinished = true;
        copiedExtent = proxy.m_extent;
        return Step::Done;
    }
    return isDrawn && !isLast ? Step::Done : Step::Failed;
}

OffscreenView::OffscreenView(rhi::Device& device, rendercore::PipelineLibrary& pipelines,
                             renderer::SceneRenderer& scene, nvrhi::Format colorFormat, OffscreenImageExchange& images)
    : m_impl(std::make_unique<Impl>(device, pipelines, scene, colorFormat, images))
{
}

OffscreenView::~OffscreenView() = default;

void OffscreenView::BeginFrame(const rhi::FramesInFlight&)
{
    Impl& impl = *m_impl;
    if (!impl.isCopying || !impl.readback->IsReady())
    {
        return;
    }
    impl.isCopying = false;
    OffscreenImage image{.m_request = impl.request, .m_extent = impl.copiedExtent};
    image.m_pixels.resize(static_cast<std::size_t>(impl.readback->GetLayout().GetByteSize()));
    if (impl.readback->Read(image.m_pixels))
    {
        ConvertToRgba(image.m_pixels, impl.colorFormat);
    }
    else
    {
        image.m_pixels.clear();
    }
    impl.images.Publish(std::move(image));
    if (!impl.resources)
    {
        impl.readback.reset();
    }
}

void OffscreenView::Draw(const OffscreenViewProxy& proxy)
{
    Impl& impl = *m_impl;
    if (proxy.m_request != 0 && proxy.m_request != impl.request)
    {
        impl.Start(proxy.m_request);
    }
    if (proxy.m_request == 0 || impl.isFinished)
    {
        impl.CountIdleFrame();
        return;
    }
    impl.idleFrames = 0;
    try
    {
        if (impl.DrawRequest(proxy) == Impl::Step::Failed)
        {
            REALITY_LOG(LogScene, Error, "Offscreen view: the request {} could not be drawn", proxy.m_request);
            impl.Fail(proxy.m_extent);
        }
    }
    catch (const std::exception& error)
    {
        REALITY_LOG(LogScene, Error, "Offscreen view: the request {} failed: {}", proxy.m_request, error.what());
        // The command list may be open, and the copy recorded in it.
        impl.isCopying = false;
        impl.resources.reset();
        impl.readback.reset();
        impl.Fail(proxy.m_extent);
    }
}

bool OffscreenView::IsCreated() const noexcept
{
    return m_impl->resources != nullptr;
}

} // namespace reality::engine
