#pragma once

#include <RealityEditor/Profiler/FrameHistory.h>

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace reality::rendercore
{
struct RdgGroupTiming;
}

namespace reality::editor
{

// The GPU times of the last frames, for each group of passes: a pass alone, or several that the render graph merged into one
// render pass, which a GPU can only time together.
//
// The rows keep their order, that of the graph in which each one was first seen, so that the table does not jump. Groups
// with the same name in a graph, such as those of the mips of a pyramid, are one row with the sum.
//
// Threads: the Game Thread.
class PassTimingHistory
{
public:
    struct Row
    {
        std::string m_name{};
        std::uint32_t m_passCount = 0; // Of the last graph with it.
        FrameHistory m_history{}; // A graph without it adds 0.
    };

    // graphNumber: FrameStats::timedGraphNumber. The same one as in the last call adds nothing: the times arrive some frames
    // late, and those of a graph are read in several frames. 0: nothing has been measured.
    void Add(std::uint64_t graphNumber, std::span<const rendercore::RdgGroupTiming> groups);
    void Clear();

    std::span<const Row> GetRows() const noexcept { return m_rows; } // Without those that are 0 in all of their history.
    const FrameHistory& GetTotal() const noexcept { return m_total; } // Sum of the groups of each graph.

private:
    struct Sum
    {
        float m_milliseconds = 0.0f;
        std::uint32_t m_passCount = 0;
    };

    std::vector<Row> m_rows;
    std::vector<Sum> m_sums; // Of the graph that is being added, one for each row. Kept to reuse its memory.
    FrameHistory m_total;
    std::uint64_t m_graphNumber = 0;
};

} // namespace reality::editor
