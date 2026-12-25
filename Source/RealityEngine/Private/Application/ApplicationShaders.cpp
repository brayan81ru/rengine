#include <RealityEngine/Application/ApplicationShaders.h>

#include <RealityCore/Material/GeneratedMaterialShader.h>
#include <RealityRHI/Device/Device.h>
#include <RealityRenderCore/Shaders/GeneratedShaderSource.h>
#include <RealityRenderCore/Shaders/PipelineLibrary.h>
#include <RealityRenderCore/Shaders/ShaderDirectory.h>
#include <RealityRenderCore/Shaders/ShaderLibrary.h>

#include <string>

// The only place of the engine that tells Shipping apart for shaders.
#if !REALITY_SHIPPING

#include <RealityRenderCore/Development/HlslCompiler.h>
#include <RealityRenderCore/Development/HlslShaderSource.h>
#include <RealityRenderCore/Development/ShaderReloader.h>

namespace reality::engine
{

struct ApplicationShaders::Impl
{
    Impl(rhi::Device& device, const std::filesystem::path& shaderDirectory, core::ThreadPool& workers)
        : compiled(shaderDirectory)
        , compiler(rendercore::HlslCompiler::GetBuildDesc())
        , source(compiled, compiler)
        , generated(source, std::string(core::GeneratedMaterialShader::kPathPrefix))
        , shaders(device, generated)
        , pipelines(device, shaders, workers)
        , reloader(workers, source, shaders, pipelines, rendercore::HlslCompiler::GetBuildDesc().sourceRoot)
    {
    }

    void Update()
    {
        // In this order: what the reloader recreates is adopted as soon as possible.
        reloader.Update();
        pipelines.Update();
    }

    // Declaration order matters: they are destroyed in reverse order.
    rendercore::ShaderDirectory compiled;
    rendercore::HlslCompiler compiler;
    rendercore::HlslShaderSource source;
    rendercore::GeneratedShaderSource generated;
    rendercore::ShaderLibrary shaders;
    rendercore::PipelineLibrary pipelines;
    rendercore::ShaderReloader reloader;
};

} // namespace reality::engine

#else

namespace reality::engine
{

struct ApplicationShaders::Impl
{
    Impl(rhi::Device& device, const std::filesystem::path& shaderDirectory, core::ThreadPool& workers)
        : compiled(shaderDirectory)
        , generated(compiled, std::string(core::GeneratedMaterialShader::kPathPrefix))
        , shaders(device, generated)
        , pipelines(device, shaders, workers)
    {
    }

    void Update() { pipelines.Update(); }

    rendercore::ShaderDirectory compiled;
    rendercore::GeneratedShaderSource generated;
    rendercore::ShaderLibrary shaders;
    rendercore::PipelineLibrary pipelines;
};

} // namespace reality::engine

#endif

namespace reality::engine
{

ApplicationShaders::ApplicationShaders(rhi::Device& device, const std::filesystem::path& shaderDirectory,
                                       core::ThreadPool& workers)
    : m_impl(std::make_unique<Impl>(device, shaderDirectory, workers))
{
}

ApplicationShaders::~ApplicationShaders() = default;

rendercore::PipelineLibrary& ApplicationShaders::GetPipelines() noexcept
{
    return m_impl->pipelines;
}

rendercore::GeneratedShaderSource& ApplicationShaders::GetGenerated() noexcept
{
    return m_impl->generated;
}

void ApplicationShaders::Update()
{
    m_impl->Update();
}

} // namespace reality::engine
