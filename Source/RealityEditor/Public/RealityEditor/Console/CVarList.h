#pragma once

#include <RealityEditor/Console/CVarRow.h>

#include <span>
#include <string_view>
#include <vector>

namespace reality::core
{
class CVarRegistry;
}

namespace reality::editor
{

// The CVars that match a search, grouped by category. The category comes from the first two parts of the name, and the
// label from the rest; metadata of their own comes with Ticket E.7.
//
// Threads: the Game Thread.
class CVarList
{
public:
    // Sorted by category and then by name. query: in the name, the help or the category, in any case; empty, all.
    void Refresh(const core::CVarRegistry& cvars, std::string_view query);

    // The row of one CVar, for whoever lists them by itself.
    static CVarRow MakeRow(const core::ICVar& cvar);

    // Valid until Refresh. The CVars must still exist.
    std::span<const CVarRow> GetRows() const noexcept { return m_rows; }

private:
    std::vector<CVarRow> m_rows;
};

} // namespace reality::editor
