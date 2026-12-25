#pragma once

namespace reality::rhi
{

// While it lives, its thread must not create pipelines: PipelineCreationMonitor counts those that it creates as banned and
// logs the first one as an error. They are created all the same.
//
// The Render Thread has one around each frame, and the Game Thread one around each update, once the start has finished.
// They may be nested.
//
// Threads: created and destroyed in the same thread, on its stack. It does not affect the others.
class PipelineCreationBan
{
public:
    PipelineCreationBan() noexcept;
    ~PipelineCreationBan();

    PipelineCreationBan(const PipelineCreationBan&) = delete;
    PipelineCreationBan& operator=(const PipelineCreationBan&) = delete;

    static bool IsActive() noexcept; // In the calling thread.
};

} // namespace reality::rhi
