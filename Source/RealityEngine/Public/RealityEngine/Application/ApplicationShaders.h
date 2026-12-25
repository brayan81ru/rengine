#pragma once

#include <filesystem>
#include <memory>

namespace reality::core
{
class ThreadPool;
}

namespace reality::rendercore
{
class GeneratedShaderSource;
class PipelineLibrary;
}

namespace reality::rhi
{
class Device;
}

namespace reality::engine
{

// The compiled shaders of an application and its pipelines. Outside of Shipping, the HLSL files of the repository are also
// applied while it runs; its .cpp is the only place that tells both apart.
//
// Ownership: FrameRenderer. The Device and the ThreadPool must outlive it. Threads: the one that records the frame.
class ApplicationShaders
{
public:
    ApplicationShaders(rhi::Device& device, const std::filesystem::path& shaderDirectory, core::ThreadPool& workers);
    ~ApplicationShaders();

    ApplicationShaders(const ApplicationShaders&) = delete;
    ApplicationShaders& operator=(const ApplicationShaders&) = delete;

    rendercore::PipelineLibrary& GetPipelines() noexcept;
    // Where the renderer adds the shaders that come inside of the materials.
    rendercore::GeneratedShaderSource& GetGenerated() noexcept;

    void Update(); // Once per frame, before recording.

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace reality::engine
