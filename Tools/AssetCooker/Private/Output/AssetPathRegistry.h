#pragma once

#include <Cook/CookReport.h>

#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <string_view>

namespace reality::cooker
{

// Paths of the assets of a manifest. It rejects what would not work on every platform.
class AssetPathRegistry
{
public:
    // False, with the reason in the report, if the path is not valid, is repeated, differs only in case
    // from another one or from a directory of another one, or has a repeated or zero id.
    bool Add(std::string_view path, CookReport& report);

private:
    std::map<std::string, std::string> m_files; // Lower case to real spelling.
    std::map<std::string, std::string> m_directories; // Same.
    std::set<std::uint64_t> m_ids;
};

} // namespace reality::cooker
