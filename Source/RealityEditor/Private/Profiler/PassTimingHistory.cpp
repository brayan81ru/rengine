#include <RealityEditor/Profiler/PassTimingHistory.h>

#include <RealityRenderCore/RDG/RdgGroupTiming.h>

#include <algorithm>
#include <cstddef>
#include <string_view>
#include <utility>

namespace reality::editor
{

void PassTimingHistory::Add(std::uint64_t graphNumber, std::span<const rendercore::RdgGroupTiming> groups)
{
    if (graphNumber == 0 || graphNumber == m_graphNumber)
    {
        return;
    }
    m_graphNumber = graphNumber;
    // Every row starts the graph with a 0, to which its groups are added.
    m_sums.assign(m_rows.size(), {});
    float total = 0.0f;
    std::size_t next = 0; // Where a new row goes: after the one of the previous group.
    for (const rendercore::RdgGroupTiming& group : groups)
    {
        total += group.milliseconds;
        const auto found = std::ranges::find(m_rows, std::string_view(group.name), &Row::m_name);
        auto index = static_cast<std::size_t>(found - m_rows.begin());
        if (found == m_rows.end())
        {
            if (group.milliseconds <= 0.0f)
            {
                continue;
            }
            index = next;
            Row row{.m_name = group.name};
            // The graphs before it was seen did not have it: its average is over the same graphs as the total.
            for (std::size_t i = 0; i < m_total.GetCount(); ++i)
            {
                row.m_history.Add(0.0f);
            }
            m_rows.insert(m_rows.begin() + static_cast<std::ptrdiff_t>(index), std::move(row));
            m_sums.insert(m_sums.begin() + static_cast<std::ptrdiff_t>(index), Sum{});
        }
        m_sums[index].m_milliseconds += group.milliseconds;
        m_sums[index].m_passCount += group.passCount;
        next = index + 1;
    }
    m_total.Add(total);
    for (std::size_t i = 0; i < m_rows.size(); ++i)
    {
        m_rows[i].m_history.Add(m_sums[i].m_milliseconds);
        if (m_sums[i].m_passCount != 0)
        {
            m_rows[i].m_passCount = m_sums[i].m_passCount;
        }
    }
    std::erase_if(m_rows, [](const Row& row) { return row.m_history.GetMax() <= 0.0f; });
}

void PassTimingHistory::Clear()
{
    m_rows.clear();
    m_total.Clear();
    m_graphNumber = 0;
}

} // namespace reality::editor
