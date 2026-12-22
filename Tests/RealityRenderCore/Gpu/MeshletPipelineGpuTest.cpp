// Pipelines with a mesh shader: creation, drawing, cache, hot reload and the clean failure without the feature,
// with synchronization validation.
#include "../../RealityCore/ScopedTempDirectory.h"
#include "../../RealityRHI/Gpu/ValidatedDevice.h"

#include <RealityCore/Log/ILogSink.h>
#include <RealityCore/Log/LogRecord.h>
#include <RealityCore/Log/Logger.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Threading/ThreadPool.h>
#include <RealityRHI/Device/DeviceCaps.h>
#include <RealityRHI/Resources/ResourceUploader.h>
#include <RealityRHI/Resources/TextureReadback.h>
#include <RealityRenderCore/Development/HlslCompiler.h>
#include <RealityRenderCore/Development/HlslShaderSource.h>
#include <RealityRenderCore/Shaders/ComputePipelineRequest.h>
#include <RealityRenderCore/Shaders/MeshletPipelineRequest.h>
#include <RealityRenderCore/Shaders/PipelineLibrary.h>
#include <RealityRenderCore/Shaders/ShaderDirectory.h>
#include <RealityRenderCore/Shaders/ShaderLibrary.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

using namespace reality;
using namespace reality::rendercore;

namespace
{

using Pixel = std::array<std::uint8_t, 4>;
using Color = std::array<float, 4>;

constexpr std::uint32_t kSize = 4;
constexpr Color kRedColor{1.0f, 0.0f, 0.0f, 1.0f};
constexpr Pixel kRed{255, 0, 0, 255};
constexpr Pixel kGreen{0, 255, 0, 255};

class ErrorSink final : public core::ILogSink
{
public:
    void Write(const core::LogRecord& record) override
    {
        if (record.m_level >= core::LogLevel::Error)
        {
            errors.emplace_back(record.m_message);
        }
    }
    void Flush() override {}

    std::size_t CountWith(std::string_view text) const
    {
        return static_cast<std::size_t>(std::count_if(errors.begin(), errors.end(), [&](const std::string& error) {
            return error.find(text) != std::string::npos;
        }));
    }

    std::vector<std::string> errors;
};

struct ScopedSink
{
    ScopedSink() { core::Logger::Get().AddSink(sink); }
    ~ScopedSink() { core::Logger::Get().RemoveSink(sink.get()); }

    std::shared_ptr<ErrorSink> sink = std::make_shared<ErrorSink>();
};

ShaderKey Key(const char* entry, nvrhi::ShaderType stage)
{
    return {"Test/MeshletTest", entry, stage, {}};
}

ShaderKey AmplificationKey() { return Key("mainAS", nvrhi::ShaderType::Amplification); }
ShaderKey MeshKey() { return Key("mainMS", nvrhi::ShaderType::Mesh); }
ShaderKey PayloadMeshKey() { return Key("PayloadMS", nvrhi::ShaderType::Mesh); }
ShaderKey PixelKey() { return Key("mainPS", nvrhi::ShaderType::Pixel); }

nvrhi::BindingLayoutHandle CreateLayout(rhi::Device& device, nvrhi::ShaderType visibility)
{
    nvrhi::BindingLayoutDesc desc;
    desc.visibility = visibility;
    desc.bindingOffsets.shaderResource = 0;
    desc.bindingOffsets.unorderedAccess = 0;
    desc.addItem(nvrhi::BindingLayoutItem::StructuredBuffer_SRV(0));
    return device.GetNvrhi().createBindingLayout(desc);
}

MeshletPipelineRequest Request(const nvrhi::BindingLayoutHandle& layout, const ShaderKey& mesh)
{
    MeshletPipelineRequest request;
    request.meshShader = mesh;
    request.pixelShader = PixelKey();
    request.bindingLayouts.push_back(layout);
    request.renderState.rasterState.cullMode = nvrhi::RasterCullMode::None;
    request.renderState.depthStencilState.depthTestEnable = false;
    request.framebufferInfo.addColorFormat(nvrhi::Format::RGBA8_UNORM);
    return request;
}

// A target of a few pixels and the color that the shaders read.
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
        m_framebuffer = device.GetNvrhi().createFramebuffer(nvrhi::FramebufferDesc().addColorAttachment(m_target));

        m_colors = device.GetNvrhi().createBuffer(
            nvrhi::BufferDesc()
                .setByteSize(sizeof(Color))
                .setStructStride(sizeof(Color))
                .setCanHaveUAVs(true)
                .setDebugName("Colors")
                .enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource));
        rhi::ResourceUploader uploader(device);
        REQUIRE(uploader.UploadBuffer(*m_colors, std::as_bytes(std::span(kRedColor))));
        REQUIRE(uploader.Submit());

        layout = CreateLayout(device, nvrhi::ShaderType::All);
        m_bindings = device.GetNvrhi().createBindingSet(
            nvrhi::BindingSetDesc().addItem(nvrhi::BindingSetItem::StructuredBuffer_SRV(0, m_colors)), layout);
        m_commands = device.GetNvrhi().createCommandList();
        REQUIRE(m_commands);
    }

    nvrhi::IBuffer* GetColors() const { return m_colors; }

    // before records in the same list, ahead of the draw.
    Pixel Draw(nvrhi::IMeshletPipeline* pipeline, const std::function<void(nvrhi::ICommandList&)>& before = {})
    {
        REQUIRE(pipeline != nullptr);
        m_commands->open();
        m_commands->clearTextureFloat(m_target, nvrhi::AllSubresources, nvrhi::Color(0.0f));
        if (before)
        {
            before(*m_commands);
        }
        nvrhi::MeshletState state;
        state.pipeline = pipeline;
        state.framebuffer = m_framebuffer;
        state.bindings = {m_bindings};
        state.viewport.addViewportAndScissorRect(m_framebuffer->getFramebufferInfo().getViewport());
        m_commands->setMeshletState(state);
        m_commands->dispatchMesh(1);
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

    nvrhi::BindingLayoutHandle layout;

private:
    rhi::Device& m_device;
    rhi::TextureReadback m_readback;
    nvrhi::TextureHandle m_target;
    nvrhi::FramebufferHandle m_framebuffer;
    nvrhi::BufferHandle m_colors;
    nvrhi::BindingSetHandle m_bindings;
    nvrhi::CommandListHandle m_commands;
};

struct Libraries
{
    explicit Libraries(rhi::Device& device)
        : shaders(device, directory)
        , pipelines(device, shaders)
    {
    }

    ShaderDirectory directory{REALITY_SHADER_OUTPUT_DIR};
    ShaderLibrary shaders;
    PipelineLibrary pipelines;
};

// False, saying so, if the GPU of this machine has no mesh shaders: the clean failure has its own test.
bool HasMeshShaders(const rhi::Device& device)
{
    if (device.GetCaps().Has(rhi::DeviceFeature::MeshShader))
    {
        return true;
    }
    MESSAGE("Skipped: the device does not have mesh shaders");
    return false;
}

} // namespace

TEST_CASE("Meshlet pipelines draw, with and without an amplification shader")
{
    RunValidated([](rhi::Device& device) {
        if (!HasMeshShaders(device))
        {
            return;
        }
        Canvas canvas(device);
        Libraries libraries(device);

        const MeshletPipelineId direct = libraries.pipelines.Request(Request(canvas.layout, MeshKey()));
        REQUIRE(libraries.pipelines.GetStatus(direct) == PipelineStatus::Ready);
        CHECK(canvas.Draw(libraries.pipelines.Get(direct)) == kRed);

        MeshletPipelineRequest amplified = Request(canvas.layout, PayloadMeshKey());
        amplified.amplificationShader = AmplificationKey();
        const MeshletPipelineId launched = libraries.pipelines.Request(amplified);
        REQUIRE(libraries.pipelines.GetStatus(launched) == PipelineStatus::Ready);
        CHECK(launched != direct);
        CHECK(canvas.Draw(libraries.pipelines.Get(launched)) == kRed);

        MeshletPipelineRequest depthOnly = Request(canvas.layout, MeshKey());
        depthOnly.pixelShader.reset();
        depthOnly.framebufferInfo = nvrhi::FramebufferInfo().setDepthFormat(nvrhi::Format::D32);
        CHECK(libraries.pipelines.GetStatus(libraries.pipelines.Request(depthOnly)) == PipelineStatus::Ready);
        CHECK(libraries.pipelines.GetStats().readyCount == 3);
        CHECK(libraries.pipelines.GetStats().failedCount == 0);
        CHECK(libraries.pipelines.GetStats().creationMilliseconds > 0.0);
    });
}

TEST_CASE("Equal meshlet requests give the same pipeline, also in workers")
{
    RunValidated([](rhi::Device& device) {
        if (!HasMeshShaders(device))
        {
            return;
        }
        core::ThreadPool workers(2);
        Canvas canvas(device);
        ShaderDirectory directory{REALITY_SHADER_OUTPUT_DIR};
        ShaderLibrary shaders(device, directory);
        PipelineLibrary pipelines(device, shaders, workers);

        const MeshletPipelineRequest request = Request(canvas.layout, MeshKey());
        const MeshletPipelineId id = pipelines.Request(request);
        CHECK(pipelines.Request(MeshletPipelineRequest(request)) == id);
        MeshletPipelineRequest culled = request;
        culled.renderState.rasterState.cullMode = nvrhi::RasterCullMode::Front;
        const MeshletPipelineId other = pipelines.Request(culled);
        CHECK(other != id);
        CHECK(pipelines.RequestNow(request) == id);
        CHECK(pipelines.GetStatus(id) == PipelineStatus::Ready);

        pipelines.WaitAll();
        pipelines.Update();
        CHECK(pipelines.GetStatus(other) == PipelineStatus::Ready);
        CHECK(pipelines.GetStats().pendingCount == 0);
        CHECK(pipelines.GetStats().readyCount == 2);
        CHECK(canvas.Draw(pipelines.Get(id)) == kRed);
    });
}

TEST_CASE("Without mesh shaders a meshlet request fails cleanly and loads nothing")
{
    const ScopedCVar disabled("r.Device.DisabledFeatures", std::string("MeshShader"));
    const ScopedSink scoped;
    RunValidated([](rhi::Device& device) {
        REQUIRE_FALSE(device.GetCaps().Has(rhi::DeviceFeature::MeshShader));
        Libraries libraries(device);
        const MeshletPipelineRequest request =
            Request(CreateLayout(device, nvrhi::ShaderType::Pixel), MeshKey());
        const MeshletPipelineId id = libraries.pipelines.Request(request);
        CHECK(libraries.pipelines.GetStatus(id) == PipelineStatus::Failed);
        CHECK(libraries.pipelines.Get(id) == nullptr);
        CHECK(libraries.pipelines.RequestNow(request) == id);
        CHECK(libraries.pipelines.GetStats().failedCount == 1);
        CHECK(libraries.shaders.GetKeys().empty());
    });
    CHECK(scoped.sink->errors.size() == 1);
    CHECK(scoped.sink->CountWith("does not have mesh shaders") == 1);
}

TEST_CASE("Wrong meshlet requests fail with their reason")
{
    const ScopedSink scoped;
    RunValidated([](rhi::Device& device) {
        if (!HasMeshShaders(device))
        {
            return;
        }
        Libraries libraries(device);
        const nvrhi::BindingLayoutHandle layout = CreateLayout(device, nvrhi::ShaderType::All);
        const auto fails = [&](const MeshletPipelineRequest& request)
        {
            return libraries.pipelines.GetStatus(libraries.pipelines.Request(request)) == PipelineStatus::Failed;
        };

        MeshletPipelineRequest request = Request(layout, MeshKey());
        request.renderState.rasterState.depthClipEnable = false;
        CHECK(fails(request));

        request = Request(layout, MeshKey());
        request.primitiveType = nvrhi::PrimitiveType::TriangleStrip;
        CHECK(fails(request));

        CHECK(fails(Request(layout, PixelKey())));
        CHECK(fails(Request(layout, Key("MissingMS", nvrhi::ShaderType::Mesh))));
        CHECK(fails(Request(CreateLayout(device, nvrhi::ShaderType::Pixel), MeshKey())));
        // Vulkan does not count the mesh stage as graphics.
        CHECK(fails(Request(CreateLayout(device, nvrhi::ShaderType::AllGraphics), MeshKey())));
        CHECK(libraries.pipelines.GetStats().failedCount == 6);
    });
    if (!scoped.sink->errors.empty())
    {
        CHECK(scoped.sink->CountWith("depth clip cannot be turned off") == 1);
        CHECK(scoped.sink->CountWith("list of triangles, lines or points") == 1);
        CHECK(scoped.sink->CountWith("is of another stage") == 1);
        CHECK(scoped.sink->CountWith("g_Colors") == 2);
    }
}

TEST_CASE("Recreate replaces a meshlet pipeline after its HLSL changes")
{
    RunValidated([](rhi::Device& device) {
        if (!HasMeshShaders(device))
        {
            return;
        }
        ScopedTempDirectory temp;
        const auto write = [&](const char* color)
        {
            const std::string text =
                std::string("struct Vertex { float4 position : SV_Position; };\n"
                            "[outputtopology(\"triangle\")] [numthreads(1, 1, 1)]\n"
                            "void mainMS(out vertices Vertex v[3], out indices uint3 t[1])\n"
                            "{ SetMeshOutputCounts(3, 1);\n"
                            "  for (uint i = 0; i < 3; ++i)\n"
                            "  { v[i].position = float4(float2((i << 1) & 2, i & 2) * 2.0 - 1.0, 0.5, 1.0); }\n"
                            "  t[0] = uint3(0, 1, 2); }\n"
                            "float4 mainPS() : SV_Target0 { return ") +
                color + "; }\n";
            REQUIRE(core::FileSystem::WriteText(temp.GetPath() / "LiveMesh.hlsl", text));
        };
        write("float4(1, 0, 0, 1)");

        HlslCompilerDesc desc = HlslCompiler::GetBuildDesc();
        desc.sourceRoot = temp.GetPath();
        HlslCompiler compiler{desc};
        ShaderDirectory compiled{temp.GetPath() / "none"};
        HlslShaderSource source{compiled, compiler};
        source.InvalidateAll(); // Nothing of this file was built: compile it from the start.
        ShaderLibrary shaders(device, source);
        PipelineLibrary pipelines(device, shaders);
        Canvas canvas(device);

        const ShaderKey mesh{"LiveMesh", "mainMS", nvrhi::ShaderType::Mesh, {}};
        const ShaderKey pixel{"LiveMesh", "mainPS", nvrhi::ShaderType::Pixel, {}};
        MeshletPipelineRequest request = Request(canvas.layout, mesh);
        request.pixelShader = pixel;
        const MeshletPipelineId id = pipelines.Request(request);
        REQUIRE(pipelines.GetStatus(id) == PipelineStatus::Ready);
        CHECK(canvas.Draw(pipelines.Get(id)) == kRed);

        write("float4(0, 1, 0, 1)");
        REQUIRE(shaders.Reload(pixel));
        pipelines.Recreate(std::array<ShaderKey, 1>{pixel});
        CHECK(canvas.Draw(pipelines.Get(id)) == kRed);
        pipelines.Update();
        CHECK(canvas.Draw(pipelines.Get(id)) == kGreen);
    });
}

// Culling on the GPU writes what mesh shaders read. The compute pass must not use the same binding sets as the draw:
// NVRHI compares the ones of setMeshletState with those of the last compute state, would not bind them, and drawing
// without descriptors hangs the GPU. ICommandList::clearState between both also avoids it.
TEST_CASE("A mesh shader reads what a compute shader wrote in the same command list")
{
    RunValidated([](rhi::Device& device) {
        if (!HasMeshShaders(device))
        {
            return;
        }
        Canvas canvas(device);
        Libraries libraries(device);
        const MeshletPipelineId draw = libraries.pipelines.Request(Request(canvas.layout, MeshKey()));

        nvrhi::BindingLayoutDesc layoutDesc;
        layoutDesc.visibility = nvrhi::ShaderType::Compute;
        layoutDesc.bindingOffsets.unorderedAccess = 0;
        layoutDesc.addItem(nvrhi::BindingLayoutItem::StructuredBuffer_UAV(1));
        const nvrhi::BindingLayoutHandle layout = device.GetNvrhi().createBindingLayout(layoutDesc);
        ComputePipelineRequest fill;
        fill.shader = Key("FillCS", nvrhi::ShaderType::Compute);
        fill.bindingLayouts.push_back(layout);
        const ComputePipelineId write = libraries.pipelines.Request(fill);
        const nvrhi::BindingSetHandle bindings = device.GetNvrhi().createBindingSet(
            nvrhi::BindingSetDesc().addItem(nvrhi::BindingSetItem::StructuredBuffer_UAV(1, canvas.GetColors())),
            layout);
        REQUIRE(libraries.pipelines.Get(write) != nullptr);

        CHECK(canvas.Draw(libraries.pipelines.Get(draw), [&](nvrhi::ICommandList& commands) {
            nvrhi::ComputeState state;
            state.pipeline = libraries.pipelines.Get(write);
            state.bindings = {bindings};
            commands.setComputeState(state);
            commands.dispatch(1);
        }) == kGreen);
    });
}
