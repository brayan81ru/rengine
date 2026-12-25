#pragma once

namespace reality::engine
{

struct FrameReport;

// Whoever needs every frame and not only the last statistics, such as a benchmark.
//
// Ownership: whoever gives it to ApplicationHost, and it must outlive its Run.
// Threads: the Render Thread. It must not wait for the Game Thread.
class IFrameObserver
{
public:
    virtual ~IFrameObserver() = default;

    IFrameObserver(const IFrameObserver&) = delete;
    IFrameObserver& operator=(const IFrameObserver&) = delete;

    virtual void OnFrameDrawn(const FrameReport& report) = 0;

protected:
    IFrameObserver() = default;
};

} // namespace reality::engine
