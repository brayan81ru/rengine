#pragma once

#include <filesystem>
#include <memory>

namespace reality::core
{
class ThreadPool;
}

namespace reality::rhi
{
class Device;
}

namespace reality::rendercore
{
class PipelineLibrary;
} // namespace reality::rendercore

namespace reality::sandbox
{

// The shaders and pipelines of the demo. Outside Shipping, the HLSL files of the repository are applied while
// it runs.
//
// Lifetime: the Device and the ThreadPool must outlive it.
// Threads: the one that records the frame.
class SandboxShaders
{
public:
    SandboxShaders(rhi::Device& device, const std::filesystem::path& shaderDirectory, core::ThreadPool& workers);
    ~SandboxShaders();

    SandboxShaders(const SandboxShaders&) = delete;
    SandboxShaders& operator=(const SandboxShaders&) = delete;

    rendercore::PipelineLibrary& GetPipelines() noexcept;

    // Once per frame, before recording.
    void Update();

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace reality::sandbox
