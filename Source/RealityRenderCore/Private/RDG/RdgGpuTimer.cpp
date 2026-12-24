#include <RealityRenderCore/RDG/RdgGpuTimer.h>

#include "../RenderCoreLogCategories.h"

#include <RealityCore/CVar/CVar.h>
#include <RealityCore/Log/Log.h>
#include <RealityRHI/Device/Device.h>

#include <nvrhi/nvrhi.h>

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace reality::rendercore
{

namespace
{

core::CVar<bool> CVarGpuTimings("r.RDG.GpuTimings", false, "Measure the GPU time of each group of passes.");

// A group and the query that measures it.
struct Sample
{
    nvrhi::TimerQueryHandle query;
    const char* name = "";
    std::uint32_t passCount = 0;
};

// One graph whose results have not been read yet.
struct GraphRecord
{
    std::vector<Sample> samples;
    nvrhi::EventQueryHandle submission;
    std::uint64_t number = 0; // See RdgGpuTimer::GetGraphNumber.
    bool isFenced = false; // submission has been set.
};

} // namespace

// NVRHI polls a timer query with vkGetQueryPoolResults. Until the GPU executes the reset that
// beginTimerQuery records, a reused query still has its previous result, and a new one must not be read at
// all. So the queries of a graph are only polled after an event query says that the GPU is done with it.
// The event query is set by the following BeginGraph, when the command list of the graph has been executed.
struct RdgGpuTimer::Impl
{
    explicit Impl(nvrhi::IDevice& usedDevice)
        : device(usedDevice)
    {
    }

    nvrhi::IDevice& device;
    std::vector<GraphRecord> records; // Oldest first. The last one is the graph being recorded.
    std::vector<GraphRecord> freeRecords;
    std::vector<nvrhi::TimerQueryHandle> freeQueries;
    std::vector<RdgGroupTiming> timings;
    std::uint64_t graphNumber = 0;
    std::uint64_t timedGraphNumber = 0;
    bool isMeasuring = false; // The graph being recorded.
    bool isGroupOpen = false;
    bool isExhausted = false; // NVRHI had no more queries. It logs an error each time it is asked.

    bool IsFinished(const GraphRecord& record) const;
    void Collect(bool publish);
    nvrhi::TimerQueryHandle AcquireQuery();
};

bool RdgGpuTimer::Impl::IsFinished(const GraphRecord& record) const
{
    if (!device.pollEventQuery(record.submission.Get()))
    {
        return false;
    }
    for (const Sample& sample : record.samples)
    {
        if (!device.pollTimerQuery(sample.query.Get()))
        {
            return false;
        }
    }
    return true;
}

void RdgGpuTimer::Impl::Collect(bool publish)
{
    for (GraphRecord& record : records)
    {
        if (!record.isFenced)
        {
            device.setEventQuery(record.submission.Get(), nvrhi::CommandQueue::Graphics);
            record.isFenced = true;
        }
    }

    for (std::size_t i = 0; i < records.size();)
    {
        GraphRecord& record = records[i];
        if (!IsFinished(record))
        {
            ++i;
            continue;
        }
        if (publish)
        {
            timings.clear();
            timedGraphNumber = record.number;
        }
        for (Sample& sample : record.samples)
        {
            // Does not wait: the poll has resolved it.
            const float seconds = device.getTimerQueryTime(sample.query.Get());
            if (publish)
            {
                timings.push_back({sample.name, sample.passCount, seconds * 1000.0f});
            }
            device.resetTimerQuery(sample.query.Get());
            freeQueries.push_back(std::move(sample.query));
        }
        record.samples.clear();
        device.resetEventQuery(record.submission.Get());
        record.isFenced = false;
        freeRecords.push_back(std::move(record));
        records.erase(records.begin() + static_cast<std::ptrdiff_t>(i));
    }
}

nvrhi::TimerQueryHandle RdgGpuTimer::Impl::AcquireQuery()
{
    if (!freeQueries.empty())
    {
        nvrhi::TimerQueryHandle query = std::move(freeQueries.back());
        freeQueries.pop_back();
        return query;
    }
    if (isExhausted)
    {
        return nullptr;
    }
    nvrhi::TimerQueryHandle query = device.createTimerQuery();
    if (!query)
    {
        isExhausted = true;
        REALITY_LOG(LogRenderCore, Warning, "RDG: no timer queries left, some passes are not measured");
    }
    return query;
}

RdgGpuTimer::RdgGpuTimer(rhi::Device& device)
    : m_impl(std::make_unique<Impl>(device.GetNvrhi()))
{
}

RdgGpuTimer::~RdgGpuTimer() = default;

void RdgGpuTimer::BeginGraph()
{
    Impl& impl = *m_impl;
    impl.isMeasuring = CVarGpuTimings.Get();
    impl.isGroupOpen = false;
    ++impl.graphNumber;
    // Also while it is off, to recover the queries of the graphs that were measured.
    impl.Collect(impl.isMeasuring);
    if (!impl.isMeasuring)
    {
        impl.timings.clear();
        impl.timedGraphNumber = 0;
        return;
    }

    GraphRecord record;
    if (!impl.freeRecords.empty())
    {
        record = std::move(impl.freeRecords.back());
        impl.freeRecords.pop_back();
    }
    else
    {
        record.submission = impl.device.createEventQuery();
    }
    record.number = impl.graphNumber;
    impl.records.push_back(std::move(record));
}

void RdgGpuTimer::BeginGroup(nvrhi::ICommandList& commandList, const char* name, std::uint32_t passCount)
{
    Impl& impl = *m_impl;
    if (!impl.isMeasuring)
    {
        return;
    }
    nvrhi::TimerQueryHandle query = impl.AcquireQuery();
    if (!query)
    {
        return;
    }
    commandList.beginTimerQuery(query.Get());
    impl.records.back().samples.push_back({std::move(query), name, passCount});
    impl.isGroupOpen = true;
}

void RdgGpuTimer::EndGroup(nvrhi::ICommandList& commandList)
{
    Impl& impl = *m_impl;
    if (impl.isGroupOpen)
    {
        commandList.endTimerQuery(impl.records.back().samples.back().query.Get());
        impl.isGroupOpen = false;
    }
}

std::span<const RdgGroupTiming> RdgGpuTimer::GetTimings() const noexcept
{
    return m_impl->timings;
}

std::uint64_t RdgGpuTimer::GetGraphNumber() const noexcept
{
    return m_impl->graphNumber;
}

std::uint64_t RdgGpuTimer::GetTimedGraphNumber() const noexcept
{
    return m_impl->timedGraphNumber;
}

} // namespace reality::rendercore
