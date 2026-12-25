#pragma once

#include <RealityRHI/Platform/WindowDesc.h>

#include <cstdint>
#include <filesystem>

namespace reality::engine
{

// How an ApplicationHost starts. Each application has its own CVars for these values, and fills it with them.
struct ApplicationHostDesc
{
    rhi::WindowDesc m_window{}; // Not visible: it is shown once it has presented some frames.
    std::filesystem::path m_shaderDirectory{}; // Of the compiled shaders, next to the executable.
    // A folder of its own below the data folder of the user, for rhi::PipelineCacheFile. Empty: no cache on disk.
    std::filesystem::path m_pipelineCacheDirectory{};
    // The pipeline set of the game, core::PipelineSetFormat::kFileName in its cooked assets. Empty: none yet, see
    // ApplicationHost::PrewarmPipelines.
    std::filesystem::path m_pipelineListFile{};
    bool m_hasImGui = true; // See FrameRenderer::Create.
    std::uint32_t m_idleMilliseconds = 10; // Pause of a frame that cannot be presented, such as while minimized.
    std::uint64_t m_frameLimit = 0; // Quits after that many frames, for unattended runs. 0: never.
};

} // namespace reality::engine
