// The shader and pipeline libraries, and the pipeline cache between two devices, with synchronization
// validation.
#include "../../RealityCore/ScopedTempDirectory.h"
#include "../../RealityRHI/Gpu/ValidatedDevice.h"

#include <RealityCore/Log/ILogSink.h>
#include <RealityCore/Log/LogRecord.h>
#include <RealityCore/Log/Logger.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityRHI/Bindless/BindlessTables.h>
#include <RealityRHI/Device/DeviceCaps.h>
#include <RealityRHI/Device/PipelineCacheFile.h>
#include <RealityRenderCore/Shaders/ComputePipelineRequest.h>
#include <RealityRenderCore/Shaders/GraphicsPipelineRequest.h>
#include <RealityRenderCore/Shaders/PipelineLibrary.h>
#include <RealityRenderCore/Shaders/Shader.h>
#include <RealityRenderCore/Shaders/ShaderDirectory.h>
#include <RealityRenderCore/Shaders/ShaderLibrary.h>

#include <doctest/doctest.h>
#include <vulkan/vulkan.hpp>

#include <array>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace reality;
using namespace reality::rendercore;

namespace
{

using Item = nvrhi::BindingLayoutItem;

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

nvrhi::BindingLayoutHandle CreateLayout(rhi::Device& device, nvrhi::ShaderType visibility,
                                        std::initializer_list<Item> items)
{
    nvrhi::BindingLayoutDesc desc;
    desc.visibility = visibility;
    desc.bindingOffsets.shaderResource = 0;
    desc.bindingOffsets.sampler = 0;
    desc.bindingOffsets.constantBuffer = 0;
    desc.bindingOffsets.unorderedAccess = 0;
    for (const Item& item : items)
    {
        desc.addItem(item);
    }
    return device.GetNvrhi().createBindingLayout(desc);
}

ShaderKey Key(const char* path, const char* entry, nvrhi::ShaderType stage, ShaderPermutation permutation = {})
{
    return {path, entry, stage, std::move(permutation)};
}

ComputePipelineRequest WriteRequest(const nvrhi::BindingLayoutHandle& layout)
{
    ComputePipelineRequest request;
    request.shader = Key("Test/RdgTest", "WriteCS", nvrhi::ShaderType::Compute);
    request.bindingLayouts.push_back(layout);
    return request;
}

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
        std::size_t count = 0;
        for (const std::string& error : errors)
        {
            count += error.find(text) != std::string::npos ? 1u : 0u;
        }
        return count;
    }

    std::vector<std::string> errors;
};

struct ScopedSink
{
    ScopedSink() { core::Logger::Get().AddSink(sink); }
    ~ScopedSink() { core::Logger::Get().RemoveSink(sink.get()); }

    std::shared_ptr<ErrorSink> sink = std::make_shared<ErrorSink>();
};

// Asks the driver, through VkPipelineCreationFeedback, whether the compute pipelines created while it lives
// were found in the cache. NVRHI does not expose it, so the function of the shared table is replaced.
class FeedbackRecorder
{
public:
    FeedbackRecorder()
    {
        s_original = VULKAN_HPP_DEFAULT_DISPATCHER.vkCreateComputePipelines;
        s_feedback = {};
        VULKAN_HPP_DEFAULT_DISPATCHER.vkCreateComputePipelines = &Create;
    }
    ~FeedbackRecorder() { VULKAN_HPP_DEFAULT_DISPATCHER.vkCreateComputePipelines = s_original; }

    static VkPipelineCreationFeedbackFlags GetFlags() { return s_feedback.flags; }

private:
    static VKAPI_ATTR VkResult VKAPI_CALL Create(VkDevice device, VkPipelineCache cache, std::uint32_t count,
                                                 const VkComputePipelineCreateInfo* infos,
                                                 const VkAllocationCallbacks* allocator, VkPipeline* pipelines)
    {
        VkComputePipelineCreateInfo info = infos[0];
        VkPipelineCreationFeedbackCreateInfo feedback{};
        feedback.sType = VK_STRUCTURE_TYPE_PIPELINE_CREATION_FEEDBACK_CREATE_INFO;
        feedback.pNext = info.pNext;
        feedback.pPipelineCreationFeedback = &s_feedback;
        info.pNext = &feedback;
        CHECK(count == 1);
        return s_original(device, cache, count, &info, allocator, pipelines);
    }

    static inline PFN_vkCreateComputePipelines s_original = nullptr;
    static inline VkPipelineCreationFeedback s_feedback{};
};

void ReportFeedback(const std::string& run)
{
    const VkPipelineCreationFeedbackFlags flags = FeedbackRecorder::GetFlags();
    std::string report = run + ": the driver gives no creation feedback";
    if ((flags & VK_PIPELINE_CREATION_FEEDBACK_VALID_BIT) != 0)
    {
        // Only recorded: drivers also have a cache of their own, and need not report the hit.
        const bool isHit = (flags & VK_PIPELINE_CREATION_FEEDBACK_APPLICATION_PIPELINE_CACHE_HIT_BIT) != 0;
        report = run + ": found in the pipeline cache of the application: " + (isHit ? "yes" : "no");
    }
    MESSAGE(report);
}

} // namespace

TEST_CASE("The second run loads the pipeline cache of the first one")
{
    const ScopedTempDirectory temp;
    // A folder that does not exist yet.
    const std::filesystem::path file = temp.GetPath() / "cache" / "Test.pipelinecache";

    for (const bool isFirst : {true, false})
    {
        CAPTURE(isFirst);
        RunValidated([&](rhi::Device& device) {
            rhi::PipelineCacheFile cache(device, file);
            CHECK(cache.Load() == (isFirst ? rhi::PipelineCacheLoadStatus::Missing
                                           : rhi::PipelineCacheLoadStatus::Loaded));
            const nvrhi::BindingLayoutHandle layout =
                CreateLayout(device, nvrhi::ShaderType::Compute, {Item::Texture_UAV(0)});
            Libraries libraries(device);
            const FeedbackRecorder feedback;
            const ComputePipelineId id = libraries.pipelines.Request(WriteRequest(layout));
            REQUIRE(libraries.pipelines.Get(id) != nullptr);
            ReportFeedback(isFirst ? "First run" : "Second run");

            const rhi::PipelineCacheSaveStatus saved = cache.Save();
            if (isFirst)
            {
                CHECK(saved == rhi::PipelineCacheSaveStatus::Written);
                CHECK(cache.Save() == rhi::PipelineCacheSaveStatus::Unchanged);
            }
            else
            {
                CHECK(saved != rhi::PipelineCacheSaveStatus::Failed);
            }
            CHECK(std::filesystem::exists(file));
        });
    }

    // A damaged file is ignored and replaced.
    REQUIRE(core::FileSystem::WriteText(file, "not a cache"));
    RunValidated([&](rhi::Device& device) {
        rhi::PipelineCacheFile cache(device, file);
        CHECK(cache.Load() == rhi::PipelineCacheLoadStatus::Corrupt);
        CHECK(cache.Save() == rhi::PipelineCacheSaveStatus::Written);
    });
}

TEST_CASE("A disabled pipeline cache neither reads nor writes")
{
    const ScopedTempDirectory temp;
    const std::filesystem::path file = temp.GetPath() / "Test.pipelinecache";
    const ScopedCVar enabled("r.PipelineCache.Enabled", false);
    RunValidated([&](rhi::Device& device) {
        rhi::PipelineCacheFile cache(device, file);
        CHECK(cache.Load() == rhi::PipelineCacheLoadStatus::Disabled);
        CHECK(cache.Save() == rhi::PipelineCacheSaveStatus::Disabled);
        CHECK_FALSE(std::filesystem::exists(file));
    });
}

TEST_CASE("A missing shader is one error with its key and path, and no pipeline")
{
    const ScopedSink scoped;
    RunValidated([&](rhi::Device& device) {
        Libraries libraries(device);
        ComputePipelineRequest request;
        request.shader = Key("Test/Missing", "main", nvrhi::ShaderType::Compute);
        const ComputePipelineId id = libraries.pipelines.Request(request);
        CHECK(libraries.pipelines.GetStatus(id) == PipelineStatus::Failed);
        CHECK(libraries.pipelines.Get(id) == nullptr);
        CHECK(libraries.pipelines.Request(request) == id);
        CHECK(libraries.shaders.Get(request.shader) == nullptr);
        CHECK(libraries.pipelines.GetStats().failedCount == 1);
        CHECK(libraries.pipelines.GetStats().readyCount == 0);
    });
    // The one of ShaderLibrary, with the path, and the one of the pipeline.
    CHECK(scoped.sink->CountWith("Test/Missing.main.spv") == 1);
    CHECK(scoped.sink->CountWith("The shader Test/Missing.main cannot be used") == 1);
    CHECK(scoped.sink->CountWith("The compute pipeline of Test/Missing.main") == 1);
    CHECK(scoped.sink->errors.size() == 2);
}

TEST_CASE("Shaders load once, and a wrong stage does not hide the right one")
{
    const ScopedSink scoped;
    RunValidated([](rhi::Device& device) {
        Libraries libraries(device);
        CHECK(libraries.shaders.Get(Key("Test/RdgTest", "WriteCS", nvrhi::ShaderType::Pixel)) == nullptr);
        const auto shader = libraries.shaders.Get(Key("Test/RdgTest", "WriteCS", nvrhi::ShaderType::Compute));
        REQUIRE(shader != nullptr);
        CHECK(libraries.shaders.Get(Key("Test/RdgTest", "WriteCS", nvrhi::ShaderType::Compute)) == shader);
    });
    CHECK(scoped.sink->errors.size() == 1);
}

TEST_CASE("Equal requests give the same pipeline, and different ones do not")
{
    RunValidated([](rhi::Device& device) {
        const nvrhi::BindingLayoutHandle layout = CreateLayout(
            device, nvrhi::ShaderType::Pixel, {Item::PushConstants(0, sizeof(nvrhi::Color))});
        Libraries libraries(device);
        GraphicsPipelineRequest request;
        request.vertexShader = Key("Test/RdgTest", "FullscreenVS", nvrhi::ShaderType::Vertex);
        request.pixelShader = Key("Test/RdgTest", "SolidPS", nvrhi::ShaderType::Pixel);
        request.bindingLayouts.push_back(layout);
        request.renderState.depthStencilState.depthTestEnable = false;
        request.framebufferInfo.addColorFormat(nvrhi::Format::RGBA8_UNORM);

        const GraphicsPipelineId first = libraries.pipelines.Request(request);
        CHECK(libraries.pipelines.GetStatus(first) == PipelineStatus::Ready);
        CHECK(libraries.pipelines.Get(first) != nullptr);
        CHECK(libraries.pipelines.Request(GraphicsPipelineRequest(request)) == first);

        GraphicsPipelineRequest culled = request;
        culled.renderState.rasterState.cullMode = nvrhi::RasterCullMode::None;
        CHECK(libraries.pipelines.Request(culled) != first);
        GraphicsPipelineRequest stencil = request;
        stencil.renderState.depthStencilState.stencilRefValue = 1;
        CHECK(libraries.pipelines.Request(stencil) != first);

        CHECK(libraries.pipelines.GetStats().readyCount == 3);
        CHECK(libraries.pipelines.GetStats().creationMilliseconds > 0.0);
    });
}

TEST_CASE("Bindless pipelines are checked against the tables, and layouts that lack something fail")
{
    const ScopedSink scoped;
    RunValidated([](rhi::Device& device) {
        const auto tables = rhi::BindlessTables::Create(device);
        REQUIRE(tables);
        const nvrhi::BindingLayoutHandle layout =
            CreateLayout(device, nvrhi::ShaderType::Compute,
                         {Item::StructuredBuffer_SRV(0), Item::Sampler(1), Item::StructuredBuffer_UAV(2),
                          Item::PushConstants(0, 4)});
        Libraries libraries(device);
        ComputePipelineRequest request;
        request.shader = Key("Test/BindlessTest", "main", nvrhi::ShaderType::Compute);
        tables->AddLayouts(request.bindingLayouts);
        request.bindingLayouts.push_back(layout);
        CHECK(libraries.pipelines.GetStatus(libraries.pipelines.Request(request)) == PipelineStatus::Ready);

        request.bindingLayouts.resize(2);
        CHECK(libraries.pipelines.GetStatus(libraries.pipelines.Request(request)) == PipelineStatus::Failed);
    });
    CHECK(scoped.sink->errors.size() == 1);
    CHECK(scoped.sink->CountWith("g_Indices") == 1);
}

TEST_CASE("The input layout must have what the vertex shader reads, with valid strides")
{
    const ScopedSink scoped;
    RunValidated([](rhi::Device& device) {
        Libraries libraries(device);
        const auto request = [&](std::uint32_t attributeCount, std::uint32_t stride)
        {
            std::array<nvrhi::VertexAttributeDesc, 2> attributes;
            attributes[0].setName("POSITION").setFormat(nvrhi::Format::RGB32_FLOAT).setElementStride(stride);
            attributes[1].setName("COLOR").setFormat(nvrhi::Format::RGBA32_FLOAT).setOffset(12).setElementStride(stride);
            GraphicsPipelineRequest pipeline;
            pipeline.vertexShader =
                Key("Test/PermutationTest", "mainVS", nvrhi::ShaderType::Vertex,
                    ShaderPermutation().Set("TINT", 1).Set("SCALE", 2));
            if (attributeCount != 0)
            {
                pipeline.inputLayout =
                    device.GetNvrhi().createInputLayout(attributes.data(), attributeCount);
            }
            pipeline.framebufferInfo.setDepthFormat(nvrhi::Format::D32);
            return libraries.pipelines.GetStatus(libraries.pipelines.Request(pipeline));
        };
        CHECK(request(2, 28) == PipelineStatus::Ready);
        CHECK(request(0, 0) == PipelineStatus::Failed);
        CHECK(request(1, 28) == PipelineStatus::Failed);
        CHECK(request(2, 30) == PipelineStatus::Failed);
    });
    CHECK(scoped.sink->errors.size() == 3);
}

TEST_CASE("Turning depth clip off fails on a device without the feature")
{
    const auto request = [](rhi::Device& device)
    {
        Libraries libraries(device);
        GraphicsPipelineRequest pipeline;
        pipeline.vertexShader = Key("Test/RdgTest", "FullscreenVS", nvrhi::ShaderType::Vertex);
        pipeline.renderState.rasterState.depthClipEnable = false;
        pipeline.framebufferInfo.setDepthFormat(nvrhi::Format::D32);
        return libraries.pipelines.GetStatus(libraries.pipelines.Request(pipeline));
    };
    RunValidated([&](rhi::Device& device) {
        const bool hasFeature = device.GetCaps().Has(rhi::DeviceFeature::DepthClipDisable);
        CHECK(request(device) == (hasFeature ? PipelineStatus::Ready : PipelineStatus::Failed));
    });

    const ScopedCVar disabled("r.Device.DisabledFeatures", std::string("DepthClipDisable"));
    const ScopedSink scoped;
    RunValidated([&](rhi::Device& device) { CHECK(request(device) == PipelineStatus::Failed); });
    CHECK(scoped.sink->CountWith("depth clip") == 1);
}
