#include "Shaders/PipelineBuilder.h"

#include "Shaders/PipelineKeyBuilder.h"
#include "Shaders/ShaderLayoutCheck.h"

#include <RealityRHI/Device/Device.h>
#include <RealityRHI/Device/DeviceCaps.h>
#include <RealityRenderCore/Shaders/ComputePipelineRequest.h>
#include <RealityRenderCore/Shaders/GraphicsPipelineRequest.h>
#include <RealityRenderCore/Shaders/MeshletPipelineRequest.h>
#include <RealityRenderCore/Shaders/Shader.h>
#include <RealityRenderCore/Shaders/ShaderLibrary.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <exception>
#include <memory>
#include <string>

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

// Runs create, and tells how long it takes.
template <typename Function>
auto Timed(double& milliseconds, Function&& create)
{
    const auto start = std::chrono::steady_clock::now();
    auto handle = create();
    milliseconds = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    return handle;
}

// Build never throws, whatever Create does. Result is a PipelineBuildResult.
template <typename Result, typename Function>
Result Guarded(Function&& create) noexcept
{
    Result result;
    try
    {
        try
        {
            result.reason = create(result);
        }
        catch (const std::exception& error)
        {
            result.reason = error.what();
        }
    }
    catch (...)
    {
        // The text of the error could not be stored either. Short enough not to allocate.
        result.reason = "exception";
    }
    if (!result.reason.empty())
    {
        result.handle = nullptr;
    }
    return result;
}

} // namespace

PipelineBuilder::PipelineBuilder(rhi::Device& device, ShaderLibrary& shaders) noexcept
    : m_device(device)
    , m_shaders(shaders)
{
}

PipelineBuildResult<nvrhi::GraphicsPipelineHandle>
PipelineBuilder::Build(const GraphicsPipelineRequest& request) const noexcept
{
    using Result = PipelineBuildResult<nvrhi::GraphicsPipelineHandle>;
    return Guarded<Result>([&](Result& result) { return Create(request, result); });
}

PipelineBuildResult<nvrhi::ComputePipelineHandle>
PipelineBuilder::Build(const ComputePipelineRequest& request) const noexcept
{
    using Result = PipelineBuildResult<nvrhi::ComputePipelineHandle>;
    return Guarded<Result>([&](Result& result) { return Create(request, result); });
}

PipelineBuildResult<nvrhi::MeshletPipelineHandle>
PipelineBuilder::Build(const MeshletPipelineRequest& request) const noexcept
{
    using Result = PipelineBuildResult<nvrhi::MeshletPipelineHandle>;
    return Guarded<Result>([&](Result& result) { return Create(request, result); });
}

std::string PipelineBuilder::Create(const GraphicsPipelineRequest& request,
                                    PipelineBuildResult<nvrhi::GraphicsPipelineHandle>& result) const
{
    if (request.vertexShader.stage != nvrhi::ShaderType::Vertex ||
        (request.pixelShader && request.pixelShader->stage != nvrhi::ShaderType::Pixel))
    {
        return "the vertex or pixel shader is of another stage";
    }
    const std::shared_ptr<const Shader> vertex = m_shaders.Get(request.vertexShader);
    const std::shared_ptr<const Shader> pixel =
        request.pixelShader ? m_shaders.Get(*request.pixelShader) : nullptr;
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

    const rhi::DeviceCaps& caps = m_device.GetCaps();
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
    const std::array<std::uint64_t, 2> hashes{vertex->contentHash, pixel ? pixel->contentHash : 0};
    result.key = PipelineKeyBuilder::Build(request, hashes);
    result.handle = Timed(result.milliseconds,
                          [&] { return m_device.GetNvrhi().createGraphicsPipeline(desc, request.framebufferInfo); });
    return result.handle ? std::string() : "NVRHI or the driver could not create it";
}

std::string PipelineBuilder::Create(const ComputePipelineRequest& request,
                                    PipelineBuildResult<nvrhi::ComputePipelineHandle>& result) const
{
    if (request.shader.stage != nvrhi::ShaderType::Compute)
    {
        return "the shader is of another stage";
    }
    const std::shared_ptr<const Shader> shader = m_shaders.Get(request.shader);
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
    const std::array<std::uint64_t, 1> hashes{shader->contentHash};
    result.key = PipelineKeyBuilder::Build(request, hashes);
    result.handle =
        Timed(result.milliseconds, [&] { return m_device.GetNvrhi().createComputePipeline(desc); });
    return result.handle ? std::string() : "NVRHI or the driver could not create it";
}

std::string PipelineBuilder::Create(const MeshletPipelineRequest& request,
                                    PipelineBuildResult<nvrhi::MeshletPipelineHandle>& result) const
{
    // Before loading anything: without the feature, not even the shader modules may be created.
    const rhi::DeviceCaps& caps = m_device.GetCaps();
    if (!caps.Has(rhi::DeviceFeature::MeshShader))
    {
        return "the device does not have mesh shaders";
    }
    if (request.meshShader.stage != nvrhi::ShaderType::Mesh ||
        (request.amplificationShader && request.amplificationShader->stage != nvrhi::ShaderType::Amplification) ||
        (request.pixelShader && request.pixelShader->stage != nvrhi::ShaderType::Pixel))
    {
        return "the amplification, mesh or pixel shader is of another stage";
    }
    if (request.primitiveType != nvrhi::PrimitiveType::TriangleList &&
        request.primitiveType != nvrhi::PrimitiveType::LineList &&
        request.primitiveType != nvrhi::PrimitiveType::PointList)
    {
        return "the primitive type is not a list of triangles, lines or points";
    }
    if (!request.renderState.rasterState.depthClipEnable)
    {
        return "depth clip cannot be turned off in a pipeline with a mesh shader";
    }

    std::string problems;
    // Loads a shader, if there is one, and adds what the layouts lack for it.
    const auto load = [&](const ShaderKey* key, std::shared_ptr<const Shader>& shader)
    {
        if (key == nullptr)
        {
            return true;
        }
        shader = m_shaders.Get(*key);
        if (!shader)
        {
            return false;
        }
        const std::string found =
            Prefixed(*key, ShaderLayoutCheck::Check(shader->reflection, request.bindingLayouts));
        problems += (problems.empty() || found.empty() ? "" : "\n") + found;
        return true;
    };

    std::shared_ptr<const Shader> amplification;
    std::shared_ptr<const Shader> mesh;
    std::shared_ptr<const Shader> pixel;
    const bool isLoaded =
        load(request.amplificationShader ? &*request.amplificationShader : nullptr, amplification) &&
        load(&request.meshShader, mesh) && load(request.pixelShader ? &*request.pixelShader : nullptr, pixel);
    if (!isLoaded)
    {
        return "a shader is not available";
    }
    if (!problems.empty())
    {
        return problems;
    }

    nvrhi::MeshletPipelineDesc desc;
    desc.AS = amplification ? amplification->handle : nullptr;
    desc.MS = mesh->handle;
    desc.PS = pixel ? pixel->handle : nullptr;
    desc.primType = request.primitiveType;
    desc.renderState = request.renderState;
    desc.bindingLayouts = request.bindingLayouts;
    const std::array<std::uint64_t, 3> hashes{amplification ? amplification->contentHash : 0, mesh->contentHash,
                                              pixel ? pixel->contentHash : 0};
    result.key = PipelineKeyBuilder::Build(request, hashes);
    result.handle = Timed(result.milliseconds,
                          [&] { return m_device.GetNvrhi().createMeshletPipeline(desc, request.framebufferInfo); });
    return result.handle ? std::string() : "NVRHI or the driver could not create it";
}

} // namespace reality::rendercore
