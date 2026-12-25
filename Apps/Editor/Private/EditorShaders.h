#pragma once

#include <filesystem>
#include <memory>

namespace reality::core
{
class ThreadPool;
}

namespace reality::rendercore
{
class PipelineLibrary;
}

namespace reality::rhi
{
class Device;
}

namespace reality::editorapp
{

// The shaders and pipelines of the editor. The HLSL files of the repository are applied while it runs, where that module
// is built.
//
// Lifetime: the Device and the ThreadPool must outlive it. Threads: the one that records the frame.
class EditorShaders
{
public:
    EditorShaders(rhi::Device& device, const std::filesystem::path& shaderDirectory, core::ThreadPool& workers);
    ~EditorShaders();

    EditorShaders(const EditorShaders&) = delete;
    EditorShaders& operator=(const EditorShaders&) = delete;

    rendercore::PipelineLibrary& GetPipelines() noexcept;

    // Once per frame, before recording.
    void Update();

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace reality::editorapp
