#pragma once

#include <filesystem>
#include <memory>

#if REALITY_SHIPPING
#error "RealityRenderCore/Development does not exist in Shipping"
#endif

namespace reality::core
{
class ThreadPool;
}

namespace reality::rendercore
{

class HlslShaderSource;
class PipelineLibrary;
class ShaderLibrary;

// Applies the changes of the HLSL files while the engine runs. One step at a time, without ever blocking:
// 1. A Background task looks for files that changed since the previous search, or since the construction.
// 2. HlslShaderSource invalidates them: a .hlsl only itself, a .hlsli everything, because who includes it is not
//    known. A .hlsl included by another one is not supported.
// 3. Background tasks reload the affected shaders of ShaderLibrary::GetKeys, one task for each.
// 4. When all have ended, PipelineLibrary::Recreate gets those that worked. Vertex and pixel shaders that changed
//    together are therefore replaced together.
// What changes meanwhile is found by the next search. An error of compilation is logged, and what was drawn
// before stays until the file changes again.
//
// CVars, both DevelopmentOnly:
// - r.Shaders.HotReload.Enabled: false starts no more searches. Defaults to true.
// - r.Shaders.HotReload.Interval: milliseconds from one search to the next, at least 1. Defaults to 500.
//
// Lifetime: everything it receives must outlive it.
// Threads: the one that records the frame, as PipelineLibrary.
class ShaderReloader
{
public:
    // sourceRoot: HlslCompilerDesc::sourceRoot. If it does not exist, a warning is logged and Update does nothing.
    ShaderReloader(core::ThreadPool& workers, HlslShaderSource& source, ShaderLibrary& shaders,
                   PipelineLibrary& pipelines, std::filesystem::path sourceRoot);

    // Waits for the tasks that have started. The others are dropped.
    ~ShaderReloader();

    ShaderReloader(const ShaderReloader&) = delete;
    ShaderReloader& operator=(const ShaderReloader&) = delete;

    // Once per frame, before PipelineLibrary::Update.
    void Update();

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace reality::rendercore
