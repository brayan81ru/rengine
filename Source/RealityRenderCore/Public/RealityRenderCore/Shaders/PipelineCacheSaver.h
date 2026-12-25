#pragma once

#include <memory>

namespace reality::core
{
class ThreadPool;
}

namespace reality::rhi
{
class PipelineCacheFile;
}

namespace reality::rendercore
{

class PipelineLibrary;

// Saves the pipeline cache while the game runs, so that a crash or a killed process loses little, and without any frame
// noticing: copying and writing it are a task of TaskPriority::Background.
//
// The keys are copied before the data of the driver is read. Thus the file never says that it has a pipeline that it lacks;
// the opposite is harmless.
//
// CVar r.PipelineCache.SaveInterval, read by every Update: seconds between two saves. Defaults to 30. 0 only saves with
// SaveNow.
//
// Ownership: ApplicationHost. The file, the library and the pool must outlive it. The destructor waits for a save in
// progress, and does not start another.
// Threads: that of the library.
class PipelineCacheSaver
{
public:
    PipelineCacheSaver(rhi::PipelineCacheFile& file, const PipelineLibrary& pipelines, core::ThreadPool& workers);
    ~PipelineCacheSaver();

    PipelineCacheSaver(const PipelineCacheSaver&) = delete;
    PipelineCacheSaver& operator=(const PipelineCacheSaver&) = delete;

    // Once per frame. Starts a save if a pipeline that the file lacks was created, the interval has passed and none is in
    // progress. Never blocks.
    void Update();

    // Returns with the file written, or unchanged if it has everything. When the start finishes and when closing.
    void SaveNow();

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace reality::rendercore
