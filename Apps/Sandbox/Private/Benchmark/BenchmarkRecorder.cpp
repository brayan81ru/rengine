#include "BenchmarkRecorder.h"

#include "GpuBlockClassifier.h"

#include <RealityCore/Assert/Assert.h>

#include <algorithm>
#include <string_view>

namespace reality::sandbox
{

BenchmarkRecorder::BenchmarkRecorder(std::size_t passCount, std::size_t frameCount)
    : m_frameCount(frameCount)
    , m_samples(passCount * frameCount)
    , m_passTimes(passCount)
{
}

FrameSample& BenchmarkRecorder::GetSample(const BenchmarkFrame& frame)
{
    const std::size_t index = frame.pass * m_frameCount + frame.index;
    REALITY_ASSERT(index < m_samples.size());
    return m_samples[index];
}

void BenchmarkRecorder::AddGameThread(const BenchmarkFrame& frame, float milliseconds)
{
    if (frame.isMeasured)
    {
        GetSample(frame).gameThread = milliseconds;
    }
}

void BenchmarkRecorder::AddFrame(const BenchmarkFrame& frame, std::uint64_t graph, float renderMilliseconds)
{
    const Clock::time_point now = Clock::now();
    if (frame.isMeasured)
    {
        FrameSample& sample = GetSample(frame);
        sample.renderThread = renderMilliseconds;
        sample.frame = m_previous ? std::chrono::duration<float, std::milli>(now - *m_previous).count() : 0.0f;
        m_pending.push_back({graph, frame});
    }
    m_previous = now;
}

void BenchmarkRecorder::AddGpu(std::uint64_t graph, std::span<const rendercore::RdgGroupTiming> timings)
{
    const auto found = std::ranges::find(m_pending, graph, &Pending::graph);
    if (found == m_pending.end() || timings.empty())
    {
        return;
    }
    FrameSample& sample = GetSample(found->frame);
    PassTimes& times = m_passTimes[found->frame.pass];
    GpuBlockClassifier classifier;
    for (const rendercore::RdgGroupTiming& timing : timings)
    {
        const std::string_view name = timing.name;
        const GpuBlock block = classifier.Classify(name);
        sample.blocks[static_cast<std::size_t>(block)] += timing.milliseconds;
        times[{block, std::string(name)}] += static_cast<double>(timing.milliseconds);
        if (name == "ShadowMask")
        {
            sample.shadowMask += timing.milliseconds;
        }
    }
    sample.hasGpu = true;
    // The older ones finished in the same frame, and their times are lost.
    m_pending.erase(m_pending.begin(), found + 1);
}

std::span<const FrameSample> BenchmarkRecorder::GetPass(std::size_t pass) const
{
    return std::span(m_samples).subspan(pass * m_frameCount, m_frameCount);
}

} // namespace reality::sandbox
