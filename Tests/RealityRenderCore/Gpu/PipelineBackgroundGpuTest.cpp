// Creation of pipelines in workers, fallbacks, recreation and reload of HLSL, with synchronization validation.
#include "../../RealityCore/ScopedTempDirectory.h"
#include "../../RealityRHI/Gpu/ValidatedDevice.h"

#include <RealityCore/Log/ILogSink.h>
#include <RealityCore/Log/LogRecord.h>
#include <RealityCore/Log/Logger.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Threading/ThreadPool.h>
#include <RealityRHI/Device/PipelineCacheFile.h>
#include <RealityRHI/Device/PipelineCreationBan.h>
#include <RealityRHI/Device/PipelineCreationMonitor.h>
#include <RealityRHI/Resources/TextureReadback.h>
#include <RealityRenderCore/Development/HlslCompiler.h>
#include <RealityRenderCore/Development/HlslShaderSource.h>
#include <RealityRenderCore/Development/ShaderReloader.h>
#include <RealityRenderCore/Shaders/GraphicsPipelineRequest.h>
#include <RealityRenderCore/Shaders/PipelineCacheSaver.h>
#include <RealityRenderCore/Shaders/PipelineKey.h>
#include <RealityRenderCore/Shaders/PipelineLibrary.h>
#include <RealityRenderCore/Shaders/ShaderDirectory.h>
#include <RealityRenderCore/Shaders/ShaderLibrary.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

using namespace reality;
using namespace reality::rendercore;
using namespace std::chrono_literals;

namespace
{

constexpr std::uint32_t kSize = 4;

using Pixel = std::array<std::uint8_t, 4>;

// Keeps a worker busy until released, so that what is submitted behind it stays pending.
class WorkerBlocker
{
public:
    explicit WorkerBlocker(core::ThreadPool& workers)
    {
        m_task = workers.Submit(
            [this]
            {
                m_hasStarted = true;
                while (!m_isReleased)
                {
                    std::this_thread::sleep_for(1ms);
                }
            });
        while (!m_hasStarted)
        {
            std::this_thread::sleep_for(1ms);
        }
        m_workers = &workers;
    }

    ~WorkerBlocker()
    {
        Release();
        m_workers->Wait(m_task);
    }

    void Release() noexcept { m_isReleased = true; }

private:
    core::ThreadPool* m_workers = nullptr;
    core::TaskHandle m_task;
    std::atomic<bool> m_hasStarted{false};
    std::atomic<bool> m_isReleased{false};
};

class ErrorSink final : public core::ILogSink
{
public:
    void Write(const core::LogRecord& record) override
    {
        if (record.m_level >= core::LogLevel::Error)
        {
            const std::scoped_lock lock(m_mutex);
            m_errors.emplace_back(record.m_message);
        }
    }
    void Flush() override {}

    std::size_t CountWith(std::string_view text) const
    {
        const std::scoped_lock lock(m_mutex);
        return static_cast<std::size_t>(std::count_if(m_errors.begin(), m_errors.end(), [&](const std::string& error) {
            return error.find(text) != std::string::npos;
        }));
    }

private:
    mutable std::mutex m_mutex;
    std::vector<std::string> m_errors;
};

struct ScopedSink
{
    ScopedSink() { core::Logger::Get().AddSink(sink); }
    ~ScopedSink() { core::Logger::Get().RemoveSink(sink.get()); }

    std::shared_ptr<ErrorSink> sink = std::make_shared<ErrorSink>();
};

// A target of a few pixels, to see which pipeline draws.
class Canvas
{
public:
    explicit Canvas(rhi::Device& device)
        : m_device(device)
        , m_readback(device)
    {
        nvrhi::TextureDesc desc;
        desc.width = kSize;
        desc.height = kSize;
        desc.format = nvrhi::Format::RGBA8_UNORM;
        desc.isRenderTarget = true;
        desc.initialState = nvrhi::ResourceStates::RenderTarget;
        desc.keepInitialState = true;
        desc.debugName = "Canvas";
        m_target = device.GetNvrhi().createTexture(desc);
        m_framebuffer =
            device.GetNvrhi().createFramebuffer(nvrhi::FramebufferDesc().addColorAttachment(m_target));

        nvrhi::BindingLayoutDesc layoutDesc;
        layoutDesc.visibility = nvrhi::ShaderType::Pixel;
        layoutDesc.bindingOffsets.constantBuffer = 0;
        layoutDesc.addItem(nvrhi::BindingLayoutItem::PushConstants(0, sizeof(nvrhi::Color)));
        m_layout = device.GetNvrhi().createBindingLayout(layoutDesc);
        m_bindings = device.GetNvrhi().createBindingSet(
            nvrhi::BindingSetDesc().addItem(nvrhi::BindingSetItem::PushConstants(0, sizeof(nvrhi::Color))),
            m_layout);
        m_commands = device.GetNvrhi().createCommandList();
        REQUIRE(m_commands);
    }

    GraphicsPipelineRequest Request(const ShaderKey& vertex, const ShaderKey& pixel) const
    {
        GraphicsPipelineRequest request;
        request.vertexShader = vertex;
        request.pixelShader = pixel;
        request.bindingLayouts.push_back(m_layout);
        request.renderState.rasterState.cullMode = nvrhi::RasterCullMode::None;
        request.renderState.depthStencilState.depthTestEnable = false;
        request.framebufferInfo.addColorFormat(nvrhi::Format::RGBA8_UNORM);
        return request;
    }

    // Draws white over black, and gives the first pixel.
    Pixel Draw(nvrhi::IGraphicsPipeline* pipeline)
    {
        REQUIRE(pipeline != nullptr);
        m_commands->open();
        m_commands->clearTextureFloat(m_target, nvrhi::AllSubresources, nvrhi::Color(0.0f));
        nvrhi::GraphicsState state;
        state.pipeline = pipeline;
        state.framebuffer = m_framebuffer;
        state.bindings = {m_bindings};
        state.viewport.addViewportAndScissorRect(m_framebuffer->getFramebufferInfo().getViewport());
        m_commands->setGraphicsState(state);
        const nvrhi::Color white(1.0f);
        m_commands->setPushConstants(&white, sizeof(white));
        m_commands->draw(nvrhi::DrawArguments().setVertexCount(3));
        REQUIRE(m_readback.Record(*m_commands, *m_target));
        m_commands->close();
        m_device.GetNvrhi().executeCommandList(m_commands);
        m_readback.MarkSubmitted(nvrhi::CommandQueue::Graphics);
        REQUIRE(m_device.WaitIdle());
        std::vector<std::byte> bytes(m_readback.GetLayout().GetByteSize());
        REQUIRE(m_readback.Read(bytes));
        return {std::to_integer<std::uint8_t>(bytes[0]), std::to_integer<std::uint8_t>(bytes[1]),
                std::to_integer<std::uint8_t>(bytes[2]), std::to_integer<std::uint8_t>(bytes[3])};
    }

private:
    rhi::Device& m_device;
    rhi::TextureReadback m_readback;
    nvrhi::TextureHandle m_target;
    nvrhi::FramebufferHandle m_framebuffer;
    nvrhi::BindingLayoutHandle m_layout;
    nvrhi::BindingSetHandle m_bindings;
    nvrhi::CommandListHandle m_commands;
};

constexpr Pixel kWhite{255, 255, 255, 255};
constexpr Pixel kRed{255, 0, 0, 0};
constexpr Pixel kGreen{0, 255, 0, 255};

GraphicsPipelineRequest SolidRequest(const Canvas& canvas)
{
    return canvas.Request({"Test/RdgTest", "FullscreenVS", nvrhi::ShaderType::Vertex, {}},
                          {"Test/RdgTest", "SolidPS", nvrhi::ShaderType::Pixel, {}});
}

// The same, writing only red, so that the pixels tell it apart.
GraphicsPipelineRequest FallbackRequest(const Canvas& canvas)
{
    GraphicsPipelineRequest request = SolidRequest(canvas);
    request.renderState.blendState.targets[0].colorWriteMask = nvrhi::ColorMask::Red;
    return request;
}

// Different pipelines of the same shaders.
GraphicsPipelineRequest VariantRequest(const Canvas& canvas, std::uint32_t number)
{
    GraphicsPipelineRequest request = SolidRequest(canvas);
    // Never the stencil of the fallback.
    request.renderState.depthStencilState.stencilRefValue = static_cast<std::uint8_t>(number + 1);
    request.renderState.blendState.targets[0].blendEnable = number % 2 != 0;
    request.renderState.blendState.targets[0].colorWriteMask = static_cast<nvrhi::ColorMask>(1 + number / 2 % 15);
    return request;
}

struct Libraries
{
    Libraries(rhi::Device& device, core::ThreadPool& workers)
        : shaders(device, directory)
        , pipelines(device, shaders, workers)
    {
    }

    ShaderDirectory directory{REALITY_SHADER_OUTPUT_DIR};
    ShaderLibrary shaders;
    PipelineLibrary pipelines;
};

// HLSL of a test, compiled while it runs.
struct LiveShaders
{
    LiveShaders()
    {
        WriteTint("float4(1, 1, 1, 1)");
        Write("Live.hlsl",
              "#include \"Tint.hlsli\"\n"
              "struct Constants { float4 color; };\n"
              "[[vk::push_constant]] Constants g_Constants;\n"
              "float4 mainVS(uint v : SV_VertexID) : SV_Position\n"
              "{ return float4(float2((v << 1) & 2, v & 2) * 2.0 - 1.0, 0.5, 1.0); }\n"
              "float4 mainPS() : SV_Target0 { return g_Constants.color * kTint; }\n");
        source.InvalidateAll();
    }

    void Write(const char* name, const std::string& text) const
    {
        REQUIRE(core::FileSystem::WriteText(temp.GetPath() / name, text));
    }

    void WriteTint(const std::string& value) const
    {
        Write("Tint.hlsli", "static const float4 kTint = " + value + ";\n");
    }

    HlslCompilerDesc Desc() const
    {
        HlslCompilerDesc desc = HlslCompiler::GetBuildDesc();
        desc.sourceRoot = temp.GetPath();
        return desc;
    }

    static ShaderKey Vertex() { return {"Live", "mainVS", nvrhi::ShaderType::Vertex, {}}; }
    static ShaderKey PixelKey() { return {"Live", "mainPS", nvrhi::ShaderType::Pixel, {}}; }

    ScopedTempDirectory temp;
    ShaderDirectory compiled{temp.GetPath() / "none"};
    HlslCompiler compiler{Desc()};
    HlslShaderSource source{compiled, compiler};
};

template <typename Condition>
bool RunFrames(ShaderReloader& reloader, PipelineLibrary& pipelines, Condition&& condition)
{
    const auto deadline = std::chrono::steady_clock::now() + 60s;
    while (std::chrono::steady_clock::now() < deadline)
    {
        reloader.Update();
        pipelines.Update();
        if (condition())
        {
            return true;
        }
        std::this_thread::sleep_for(1ms);
    }
    return false;
}

double Milliseconds(std::chrono::steady_clock::time_point since)
{
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - since).count();
}

} // namespace

TEST_CASE("A pipeline is pending while its worker is busy, and the fallback is drawn until it is ready")
{
    RunValidated([](rhi::Device& device) {
        core::ThreadPool workers(1);
        Canvas canvas(device);
        Libraries libraries(device, workers);
        WorkerBlocker blocker(workers);

        const GraphicsPipelineId fallback = libraries.pipelines.RequestNow(FallbackRequest(canvas));
        REQUIRE(libraries.pipelines.GetStatus(fallback) == PipelineStatus::Ready);
        const GraphicsPipelineId id = libraries.pipelines.Request(SolidRequest(canvas));
        libraries.pipelines.Update();
        CHECK(libraries.pipelines.GetStatus(id) == PipelineStatus::Pending);
        CHECK(libraries.pipelines.Get(id) == nullptr);
        CHECK(libraries.pipelines.GetStats().pendingCount == 1);
        CHECK(libraries.pipelines.Request(SolidRequest(canvas)) == id);
        CHECK(canvas.Draw(libraries.pipelines.Get(id, fallback)) == kRed);

        blocker.Release();
        libraries.pipelines.WaitAll();
        CHECK(libraries.pipelines.GetStatus(id) == PipelineStatus::Ready);
        CHECK(libraries.pipelines.GetStats().pendingCount == 0);
        CHECK(libraries.pipelines.GetStats().readyCount == 2);
        CHECK(canvas.Draw(libraries.pipelines.Get(id, fallback)) == kWhite);
    });
}

TEST_CASE("RequestNow of a pending pipeline does not return until it is ready")
{
    RunValidated([](rhi::Device& device) {
        core::ThreadPool workers(1);
        Canvas canvas(device);
        Libraries libraries(device, workers);
        const WorkerBlocker blocker(workers);

        const GraphicsPipelineId id = libraries.pipelines.Request(SolidRequest(canvas));
        CHECK(libraries.pipelines.GetStatus(id) == PipelineStatus::Pending);
        CHECK(libraries.pipelines.RequestNow(SolidRequest(canvas)) == id);
        CHECK(libraries.pipelines.GetStatus(id) == PipelineStatus::Ready);
        CHECK(libraries.pipelines.GetStats().pendingCount == 0);
    });
}

TEST_CASE("In both modes Request creates nothing in the calling thread")
{
    for (const std::int32_t mode : {0, 1})
    {
        const ScopedCVar creation("r.Pipelines.CreationMode", mode);
        RunValidated([](rhi::Device& device) {
            core::ThreadPool workers(2);
            Canvas canvas(device);
            Libraries libraries(device, workers);
            GraphicsPipelineId id{};
            {
                const rhi::PipelineCreationBan ban;
                id = libraries.pipelines.Request(SolidRequest(canvas));
            }
            libraries.pipelines.WaitAll();
            CHECK(libraries.pipelines.GetStatus(id) == PipelineStatus::Ready);
            CHECK(rhi::PipelineCreationMonitor::GetStats().banned == 0);
            CHECK(rhi::PipelineCreationMonitor::GetStats().created == 1);
        });
    }
}

// The second run of the same requests knows their keys, and the driver is asked for the same number of pipelines.
TEST_CASE("The keys of a run are known by the next one")
{
    const ScopedTempDirectory temp;
    for (const bool isFirst : {true, false})
    {
        CAPTURE(isFirst);
        RunValidated([&](rhi::Device& device) {
            core::ThreadPool workers(2);
            Canvas canvas(device);
            rhi::PipelineCacheFile file(device, temp.GetPath());
            CHECK(file.Load() == (isFirst ? rhi::PipelineCacheLoadStatus::Missing
                                          : rhi::PipelineCacheLoadStatus::Loaded));
            Libraries libraries(device, workers);
            libraries.pipelines.SetKnownKeys(file.GetKeys(PipelineKey::kVersion));
            PipelineCacheSaver saver(file, libraries.pipelines, workers);
            static_cast<void>(libraries.pipelines.Request(VariantRequest(canvas, 0)));
            static_cast<void>(libraries.pipelines.Request(VariantRequest(canvas, 1), PipelineUrgency::Predicted));
            libraries.pipelines.WaitAll();
            const PipelineProgress progress = libraries.pipelines.GetProgress();
            CHECK(progress.Get(PipelineUrgency::InUse).finished == 1);
            CHECK(progress.Get(PipelineUrgency::Predicted).finished == 1);
            CHECK(progress.known == (isFirst ? 0u : 2u));
            CHECK(progress.compiled == (isFirst ? 2u : 0u));
            saver.SaveNow();
            file.ConfirmLoad();
        });
    }
}

// A cache that was loaded twice without getting to a frame is thrown away.
TEST_CASE("A pipeline cache that two runs did not survive is discarded")
{
    const ScopedTempDirectory temp;
    RunValidated([&](rhi::Device& device) {
        rhi::PipelineCacheFile file(device, temp.GetPath());
        CHECK(file.Save() == rhi::PipelineCacheSaveStatus::Written);
        CHECK(file.Load() == rhi::PipelineCacheLoadStatus::Loaded);
        CHECK(file.Load() == rhi::PipelineCacheLoadStatus::Loaded);
        CHECK(file.Load() == rhi::PipelineCacheLoadStatus::Discarded);
        CHECK_FALSE(std::filesystem::exists(file.GetPath()));
    });
    // An update of the driver.
    RunValidated([&](rhi::Device& device) {
        rhi::PipelineCacheFile file(device, temp.GetPath());
        CHECK(file.Save() == rhi::PipelineCacheSaveStatus::Written);
        const ScopedCVar driver("r.PipelineCache.SimulatedDriverVersion", std::int32_t{1});
        CHECK(file.Load() == rhi::PipelineCacheLoadStatus::Incompatible);
    });
}

TEST_CASE("A failed pipeline of a worker is logged once and the fallback stays")
{
    const ScopedSink scoped;
    RunValidated([](rhi::Device& device) {
        core::ThreadPool workers(2);
        Canvas canvas(device);
        Libraries libraries(device, workers);
        const GraphicsPipelineId fallback = libraries.pipelines.RequestNow(FallbackRequest(canvas));
        GraphicsPipelineRequest request = SolidRequest(canvas);
        request.pixelShader->entry = "MissingPS";
        const GraphicsPipelineId id = libraries.pipelines.Request(request);
        libraries.pipelines.WaitAll();
        libraries.pipelines.Update();
        CHECK(libraries.pipelines.GetStatus(id) == PipelineStatus::Failed);
        CHECK(libraries.pipelines.GetStats().failedCount == 1);
        CHECK(canvas.Draw(libraries.pipelines.Get(id, fallback)) == kRed);
        const std::vector<ShaderKey> keys = libraries.shaders.GetKeys();
        CHECK(std::find(keys.begin(), keys.end(), *request.pixelShader) != keys.end());
        CHECK(keys.size() == 3);
        CHECK_FALSE(libraries.shaders.Reload(*request.pixelShader));
    });
    CHECK(scoped.sink->CountWith("The graphics pipeline of Test/RdgTest.FullscreenVS") == 1);
    CHECK(scoped.sink->CountWith("The shader Test/RdgTest.MissingPS cannot be reloaded") == 1);
}

TEST_CASE("Destroying the library with work pending neither blocks nor breaks")
{
    RunValidated([](rhi::Device& device) {
        core::ThreadPool workers(1);
        Canvas canvas(device);
        {
            Libraries libraries(device, workers);
            const WorkerBlocker blocker(workers);
            for (std::uint32_t i = 0; i < 16; ++i)
            {
                static_cast<void>(libraries.pipelines.Request(VariantRequest(canvas, i)));
            }
            CHECK(libraries.pipelines.GetStats().pendingCount == 16);
            // The blocker is destroyed first, so the library may still have all of them queued.
        }
        {
            // Destroyed with the worker still blocked: what has not started is dropped.
            const WorkerBlocker blocker(workers);
            Libraries libraries(device, workers);
            static_cast<void>(libraries.pipelines.Request(VariantRequest(canvas, 0)));
        }
        // And while the workers are creating them.
        core::ThreadPool several(4);
        for (int round = 0; round < 8; ++round)
        {
            Libraries libraries(device, several);
            for (std::uint32_t i = 0; i < 16; ++i)
            {
                static_cast<void>(libraries.pipelines.Request(VariantRequest(canvas, i)));
            }
        }
    });
}

TEST_CASE("Recreate keeps the ids, swaps on Update, and keeps the previous pipeline if it fails")
{
    const ScopedSink scoped;
    RunValidated([](rhi::Device& device) {
        LiveShaders live;
        Canvas canvas(device);
        ShaderLibrary shaders(device, live.source);
        // Without workers.
        PipelineLibrary pipelines(device, shaders);
        const GraphicsPipelineId id =
            pipelines.Request(canvas.Request(LiveShaders::Vertex(), LiveShaders::PixelKey()));
        REQUIRE(pipelines.GetStatus(id) == PipelineStatus::Ready);
        CHECK(canvas.Draw(pipelines.Get(id)) == kWhite);

        const std::array<ShaderKey, 1> changed{LiveShaders::PixelKey()};
        const auto recreate = [&]
        {
            REQUIRE(shaders.Reload(LiveShaders::PixelKey()));
            pipelines.Recreate(changed);
        };
        live.WriteTint("float4(0, 1, 0, 1)");
        recreate();
        CHECK(canvas.Draw(pipelines.Get(id)) == kWhite);
        pipelines.Update();
        CHECK(canvas.Draw(pipelines.Get(id)) == kGreen);

        // It uses a resource that the layouts do not have.
        live.Write("Tint.hlsli", "Texture2D<float4> g_Extra;\n"
                                 "#define kTint g_Extra.Load(int3(0, 0, 0))\n");
        nvrhi::IGraphicsPipeline* const previous = pipelines.Get(id);
        recreate();
        pipelines.Update();
        CHECK(pipelines.GetStatus(id) == PipelineStatus::Ready);
        CHECK(pipelines.Get(id) == previous);
        CHECK(pipelines.GetStats().readyCount == 1);
        CHECK(pipelines.GetStats().pendingCount == 0);
    });
    CHECK(scoped.sink->CountWith("cannot be recreated, the previous one stays") == 1);
}

TEST_CASE("Recreate during a creation repeats it, and tries failed pipelines again")
{
    const ScopedSink scoped;
    RunValidated([](rhi::Device& device) {
        LiveShaders live;
        live.WriteTint("broken");
        core::ThreadPool workers(1);
        Canvas canvas(device);
        ShaderLibrary shaders(device, live.source);
        PipelineLibrary pipelines(device, shaders, workers);
        const std::array<ShaderKey, 1> changed{LiveShaders::PixelKey()};
        const GraphicsPipelineRequest request =
            canvas.Request(LiveShaders::Vertex(), LiveShaders::PixelKey());
        const GraphicsPipelineId id = pipelines.RequestNow(request);
        REQUIRE(pipelines.GetStatus(id) == PipelineStatus::Failed);

        live.WriteTint("float4(1, 1, 1, 1)");
        // Both include the file that was broken.
        REQUIRE(shaders.Reload(LiveShaders::Vertex()));
        REQUIRE(shaders.Reload(LiveShaders::PixelKey()));
        WorkerBlocker blocker(workers);
        pipelines.Recreate(changed);
        pipelines.Recreate(changed); // While the first one is pending.
        pipelines.Update();
        CHECK(pipelines.GetStatus(id) == PipelineStatus::Failed);
        CHECK(pipelines.GetStats().pendingCount == 1);
        blocker.Release();
        pipelines.WaitAll();
        CHECK(pipelines.GetStatus(id) == PipelineStatus::Ready);
        CHECK(pipelines.GetStats().failedCount == 0);
        CHECK(pipelines.GetStats().readyCount == 1);
        CHECK(pipelines.GetStats().pendingCount == 0);
        CHECK(canvas.Draw(pipelines.Get(id)) == kWhite);
    });
}

TEST_CASE("ShaderReloader applies the changes of HLSL files, and keeps what works")
{
    const ScopedCVar interval("r.Shaders.HotReload.Interval", std::int32_t{1});
    const ScopedSink scoped;
    RunValidated([&](rhi::Device& device) {
        LiveShaders live;
        core::ThreadPool workers(2);
        Canvas canvas(device);
        ShaderLibrary shaders(device, live.source);
        PipelineLibrary pipelines(device, shaders, workers);
        ShaderReloader reloader(workers, live.source, shaders, pipelines, live.temp.GetPath());
        const GraphicsPipelineId id =
            pipelines.RequestNow(canvas.Request(LiveShaders::Vertex(), LiveShaders::PixelKey()));
        REQUIRE(pipelines.GetStatus(id) == PipelineStatus::Ready);

        nvrhi::IGraphicsPipeline* previous = pipelines.Get(id);
        const auto isReplaced = [&] { return pipelines.Get(id) != previous; };
        // An included file.
        live.WriteTint("float4(0, 1, 0, 1)");
        REQUIRE(RunFrames(reloader, pipelines, isReplaced));
        CHECK(canvas.Draw(pipelines.Get(id)) == kGreen);

        previous = pipelines.Get(id);
        live.WriteTint("does not compile");
        REQUIRE(RunFrames(reloader, pipelines,
                          [&] { return scoped.sink->CountWith("Live.mainPS cannot be reloaded") > 0; }));
        CHECK(pipelines.Get(id) == previous);

        live.WriteTint("float4(1, 1, 1, 1)");
        REQUIRE(RunFrames(reloader, pipelines,
                          [&] { return isReplaced() && pipelines.GetStats().pendingCount == 0; }));
        CHECK(canvas.Draw(pipelines.Get(id)) == kWhite);

        // Destroyed with tasks in flight.
        live.WriteTint("float4(0, 1, 0, 1) ");
        std::this_thread::sleep_for(5ms);
        reloader.Update();
        std::this_thread::sleep_for(20ms);
        reloader.Update();
    });
}

TEST_CASE("Cost of Request and Update with many new pipelines")
{
    constexpr std::uint32_t kCount = 128;
    for (const std::int32_t mode : {0, 1})
    {
        const ScopedCVar creation("r.Pipelines.CreationMode", mode);
        RunValidated([&](rhi::Device& device) {
            core::ThreadPool workers(core::ThreadPool::GetDefaultWorkerCount());
            Canvas canvas(device);
            Libraries libraries(device, workers);
            // Loading the shaders is not what is measured.
            static_cast<void>(libraries.pipelines.RequestNow(FallbackRequest(canvas)));

            double worstRequest = 0.0;
            const auto start = std::chrono::steady_clock::now();
            for (std::uint32_t i = 0; i < kCount; ++i)
            {
                const auto before = std::chrono::steady_clock::now();
                static_cast<void>(libraries.pipelines.Request(VariantRequest(canvas, i)));
                worstRequest = std::max(worstRequest, Milliseconds(before));
            }
            const double requests = Milliseconds(start);
            double worstUpdate = 0.0;
            std::uint32_t frames = 0;
            while (libraries.pipelines.GetStats().pendingCount != 0)
            {
                const auto before = std::chrono::steady_clock::now();
                libraries.pipelines.Update();
                worstUpdate = std::max(worstUpdate, Milliseconds(before));
                ++frames;
                std::this_thread::sleep_for(1ms);
            }
            const double elapsed = Milliseconds(start);
            CHECK(libraries.pipelines.GetStats().readyCount == kCount + 1);
            MESSAGE(std::string(mode == 0 ? "Precompile" : "Background")
                    << ", " << kCount << " pipelines, " << workers.GetWorkerCount() << " workers: requests "
                    << requests << " ms (worst " << worstRequest << " ms), worst Update " << worstUpdate
                    << " ms, all ready after " << elapsed << " ms and " << frames << " updates, driver "
                    << libraries.pipelines.GetStats().creationMilliseconds << " ms");
        });
    }
}
