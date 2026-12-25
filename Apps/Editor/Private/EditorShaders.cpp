#include "EditorShaders.h"

#include <RealityRHI/Device/Device.h>
#include <RealityRenderCore/Shaders/PipelineLibrary.h>
#include <RealityRenderCore/Shaders/ShaderDirectory.h>
#include <RealityRenderCore/Shaders/ShaderLibrary.h>

// The only place of the editor that tells Shipping apart for shaders.
#if !REALITY_SHIPPING

#include <RealityRenderCore/Development/HlslCompiler.h>
#include <RealityRenderCore/Development/HlslShaderSource.h>
#include <RealityRenderCore/Development/ShaderReloader.h>

namespace reality::editorapp
{

struct EditorShaders::Impl
{
    Impl(rhi::Device& device, const std::filesystem::path& shaderDirectory, core::ThreadPool& workers)
        : compiled(shaderDirectory)
        , compiler(rendercore::HlslCompiler::GetBuildDesc())
        , source(compiled, compiler)
        , shaders(device, source)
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
    rendercore::ShaderLibrary shaders;
    rendercore::PipelineLibrary pipelines;
    rendercore::ShaderReloader reloader;
};

} // namespace reality::editorapp

#else

namespace reality::editorapp
{

struct EditorShaders::Impl
{
    Impl(rhi::Device& device, const std::filesystem::path& shaderDirectory, core::ThreadPool& workers)
        : compiled(shaderDirectory)
        , shaders(device, compiled)
        , pipelines(device, shaders, workers)
    {
    }

    void Update() { pipelines.Update(); }

    rendercore::ShaderDirectory compiled;
    rendercore::ShaderLibrary shaders;
    rendercore::PipelineLibrary pipelines;
};

} // namespace reality::editorapp

#endif

namespace reality::editorapp
{

EditorShaders::EditorShaders(rhi::Device& device, const std::filesystem::path& shaderDirectory,
                               core::ThreadPool& workers)
    : m_impl(std::make_unique<Impl>(device, shaderDirectory, workers))
{
}

EditorShaders::~EditorShaders() = default;

rendercore::PipelineLibrary& EditorShaders::GetPipelines() noexcept
{
    return m_impl->pipelines;
}

void EditorShaders::Update()
{
    m_impl->Update();
}

} // namespace reality::editorapp
