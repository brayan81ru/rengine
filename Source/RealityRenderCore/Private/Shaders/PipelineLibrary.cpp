#include <RealityRenderCore/Shaders/PipelineLibrary.h>

#include "RenderCoreLogCategories.h"
#include "Shaders/PipelineRequestEquality.h"
#include "Shaders/ShaderLayoutCheck.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Log/Log.h>
#include <RealityRHI/Device/Device.h>
#include <RealityRHI/Device/DeviceCaps.h>
#include <RealityRenderCore/Shaders/ComputePipelineRequest.h>
#include <RealityRenderCore/Shaders/GraphicsPipelineRequest.h>
#include <RealityRenderCore/Shaders/Shader.h>
#include <RealityRenderCore/Shaders/ShaderLibrary.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <exception>
#include <string>
#include <utility>
#include <vector>

namespace reality::rendercore
{

namespace
{

// On any platform, so that what works on one works on all. MoltenVK needs it.
constexpr std::uint32_t kStrideAlignment = 4;

std::string Prefixed(const ShaderKey& key, const std::string& problems)
{
    return problems.empty() ? std::string() : key.ToString() + ":\n" + problems;
}

// Empty if the input layout has what the vertex shader reads.
std::string CheckInputLayout(const ShaderReflection& shader, nvrhi::IInputLayout* layout,
                             std::uint32_t deviceAlignment)
{
    std::uint32_t locationCount = 0;
    const std::uint32_t attributeCount = layout != nullptr ? layout->getNumAttributes() : 0;
    const std::uint32_t alignment = std::max(kStrideAlignment, deviceAlignment);
    for (std::uint32_t i = 0; i < attributeCount; ++i)
    {
        const nvrhi::VertexAttributeDesc& attribute = *layout->getAttributeDesc(i);
        locationCount += attribute.arraySize;
        if (attribute.elementStride == 0 || attribute.elementStride % alignment != 0)
        {
            return "the input layout has the attribute \"" + attribute.name + "\" with a stride of " +
                   std::to_string(attribute.elementStride) + ", which is zero or not a multiple of " +
                   std::to_string(alignment);
        }
    }
    if (!shader.vertexInputLocations.empty() && shader.vertexInputLocations.back() >= locationCount)
    {
        return "the input layout has " + std::to_string(locationCount) +
               " locations and the vertex shader reads the location " +
               std::to_string(shader.vertexInputLocations.back());
    }
    return {};
}

} // namespace

struct PipelineLibrary::Impl
{
    struct Graphics
    {
        GraphicsPipelineRequest request;
        nvrhi::GraphicsPipelineHandle handle;
        PipelineStatus status = PipelineStatus::Failed;
    };

    struct Compute
    {
        ComputePipelineRequest request;
        nvrhi::ComputePipelineHandle handle;
        PipelineStatus status = PipelineStatus::Failed;
    };

    Impl(rhi::Device& usedDevice, ShaderLibrary& usedShaders)
        : device(usedDevice)
        , shaders(usedShaders)
    {
    }

    // The reason why it could not be created, or empty.
    std::string Create(Graphics& pipeline);
    std::string Create(Compute& pipeline);

    void Count(PipelineStatus status) noexcept
    {
        ++(status == PipelineStatus::Ready ? stats.readyCount : stats.failedCount);
    }

    // Runs create, and adds the time it takes.
    template <typename Function>
    auto Timed(Function&& create)
    {
        const auto start = std::chrono::steady_clock::now();
        auto handle = create();
        stats.creationMilliseconds +=
            std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
        return handle;
    }

    rhi::Device& device;
    ShaderLibrary& shaders;
    std::vector<Graphics> graphics; // By id.
    std::vector<Compute> compute;   // By id.
    PipelineLibraryStats stats;
};

std::string PipelineLibrary::Impl::Create(Graphics& pipeline)
{
    const GraphicsPipelineRequest& request = pipeline.request;
    if (request.vertexShader.stage != nvrhi::ShaderType::Vertex ||
        (request.pixelShader && request.pixelShader->stage != nvrhi::ShaderType::Pixel))
    {
        return "the vertex or pixel shader is of another stage";
    }
    const std::shared_ptr<const Shader> vertex = shaders.Get(request.vertexShader);
    const std::shared_ptr<const Shader> pixel =
        request.pixelShader ? shaders.Get(*request.pixelShader) : nullptr;
    if (!vertex || (request.pixelShader && !pixel))
    {
        return "a shader is not available";
    }

    std::string problems = Prefixed(request.vertexShader,
                                    ShaderLayoutCheck::Check(vertex->reflection, request.bindingLayouts));
    if (pixel)
    {
        const std::string ofPixel = Prefixed(*request.pixelShader,
                                             ShaderLayoutCheck::Check(pixel->reflection, request.bindingLayouts));
        problems += (problems.empty() || ofPixel.empty() ? "" : "\n") + ofPixel;
    }
    if (!problems.empty())
    {
        return problems;
    }

    const rhi::DeviceCaps& caps = device.GetCaps();
    problems = CheckInputLayout(vertex->reflection, request.inputLayout,
                                caps.portability.minVertexStrideAlignment);
    if (!problems.empty())
    {
        return problems;
    }
    if (request.primitiveType == nvrhi::PrimitiveType::TriangleFan && !caps.portability.triangleFans)
    {
        return "the device does not have triangle fans";
    }
    if (!request.renderState.rasterState.depthClipEnable && !caps.Has(rhi::DeviceFeature::DepthClipDisable))
    {
        return "the device cannot turn depth clip off";
    }

    nvrhi::GraphicsPipelineDesc desc;
    desc.VS = vertex->handle;
    desc.PS = pixel ? pixel->handle : nullptr;
    desc.inputLayout = request.inputLayout;
    desc.primType = request.primitiveType;
    desc.renderState = request.renderState;
    desc.bindingLayouts = request.bindingLayouts;
    pipeline.handle = Timed(
        [&] { return device.GetNvrhi().createGraphicsPipeline(desc, request.framebufferInfo); });
    return pipeline.handle ? std::string() : "NVRHI or the driver could not create it";
}

std::string PipelineLibrary::Impl::Create(Compute& pipeline)
{
    const ComputePipelineRequest& request = pipeline.request;
    if (request.shader.stage != nvrhi::ShaderType::Compute)
    {
        return "the shader is of another stage";
    }
    const std::shared_ptr<const Shader> shader = shaders.Get(request.shader);
    if (!shader)
    {
        return "a shader is not available";
    }
    std::string problems = Prefixed(request.shader,
                                    ShaderLayoutCheck::Check(shader->reflection, request.bindingLayouts));
    if (!problems.empty())
    {
        return problems;
    }

    nvrhi::ComputePipelineDesc desc;
    desc.CS = shader->handle;
    desc.bindingLayouts = request.bindingLayouts;
    pipeline.handle = Timed([&] { return device.GetNvrhi().createComputePipeline(desc); });
    return pipeline.handle ? std::string() : "NVRHI or the driver could not create it";
}

PipelineLibrary::PipelineLibrary(rhi::Device& device, ShaderLibrary& shaders)
    : m_impl(std::make_unique<Impl>(device, shaders))
{
}

PipelineLibrary::~PipelineLibrary() = default;

GraphicsPipelineId PipelineLibrary::Request(const GraphicsPipelineRequest& request)
{
    for (std::size_t i = 0; i < m_impl->graphics.size(); ++i)
    {
        if (PipelineRequestEquality::AreEqual(m_impl->graphics[i].request, request))
        {
            return static_cast<GraphicsPipelineId>(i);
        }
    }

    Impl::Graphics pipeline{request, nullptr, PipelineStatus::Failed};
    std::string reason;
    try
    {
        reason = m_impl->Create(pipeline);
    }
    catch (const std::exception& error)
    {
        reason = error.what();
    }
    if (reason.empty())
    {
        pipeline.status = PipelineStatus::Ready;
    }
    else
    {
        REALITY_LOG(LogRenderCore, Error, "The graphics pipeline of {} and {} cannot be created: {}",
                    request.vertexShader.ToString(),
                    request.pixelShader ? request.pixelShader->ToString() : "no pixel shader", reason);
    }
    m_impl->Count(pipeline.status);
    m_impl->graphics.push_back(std::move(pipeline));
    return static_cast<GraphicsPipelineId>(m_impl->graphics.size() - 1);
}

ComputePipelineId PipelineLibrary::Request(const ComputePipelineRequest& request)
{
    for (std::size_t i = 0; i < m_impl->compute.size(); ++i)
    {
        if (PipelineRequestEquality::AreEqual(m_impl->compute[i].request, request))
        {
            return static_cast<ComputePipelineId>(i);
        }
    }

    Impl::Compute pipeline{request, nullptr, PipelineStatus::Failed};
    std::string reason;
    try
    {
        reason = m_impl->Create(pipeline);
    }
    catch (const std::exception& error)
    {
        reason = error.what();
    }
    if (reason.empty())
    {
        pipeline.status = PipelineStatus::Ready;
    }
    else
    {
        REALITY_LOG(LogRenderCore, Error, "The compute pipeline of {} cannot be created: {}",
                    request.shader.ToString(), reason);
    }
    m_impl->Count(pipeline.status);
    m_impl->compute.push_back(std::move(pipeline));
    return static_cast<ComputePipelineId>(m_impl->compute.size() - 1);
}

PipelineStatus PipelineLibrary::GetStatus(GraphicsPipelineId id) const noexcept
{
    REALITY_ASSERT(ToIndex(id) < m_impl->graphics.size());
    return m_impl->graphics[ToIndex(id)].status;
}

PipelineStatus PipelineLibrary::GetStatus(ComputePipelineId id) const noexcept
{
    REALITY_ASSERT(ToIndex(id) < m_impl->compute.size());
    return m_impl->compute[ToIndex(id)].status;
}

nvrhi::IGraphicsPipeline* PipelineLibrary::Get(GraphicsPipelineId id) const noexcept
{
    REALITY_ASSERT(ToIndex(id) < m_impl->graphics.size());
    const Impl::Graphics& pipeline = m_impl->graphics[ToIndex(id)];
    return pipeline.status == PipelineStatus::Ready ? pipeline.handle.Get() : nullptr;
}

nvrhi::IComputePipeline* PipelineLibrary::Get(ComputePipelineId id) const noexcept
{
    REALITY_ASSERT(ToIndex(id) < m_impl->compute.size());
    const Impl::Compute& pipeline = m_impl->compute[ToIndex(id)];
    return pipeline.status == PipelineStatus::Ready ? pipeline.handle.Get() : nullptr;
}

PipelineLibraryStats PipelineLibrary::GetStats() const noexcept
{
    return m_impl->stats;
}

} // namespace reality::rendercore
