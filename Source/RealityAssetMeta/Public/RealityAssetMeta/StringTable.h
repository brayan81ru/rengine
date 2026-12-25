#pragma once

#include <RealityCore/Formats/FileString.h>

#include <cstddef>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace reality::assetmeta
{

// Contents of a Strings section: each distinct text once, in byte order and without gaps. See
// core::FileString. Add every text, call Build once and then Find.
class StringTable
{
public:
    void Add(std::string_view text);

    std::vector<std::byte> Build();

    // {0, 0} for the empty string.
    core::FileString Find(std::string_view text) const;

private:
    std::set<std::string, std::less<>> m_texts;
    std::map<std::string, core::FileString, std::less<>> m_locations;
};

} // namespace reality::assetmeta
