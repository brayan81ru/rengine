#include <RealityEditor/Assets/AssetListing.h>

#include <RealityEditor/Assets/AssetCatalogData.h>
#include <RealityEditorUI/Widgets/SearchField.h>

#include <algorithm>

namespace reality::editor
{
namespace
{

bool IsDigit(char character) noexcept
{
    return character >= '0' && character <= '9';
}

int Lower(char character) noexcept
{
    return character >= 'A' && character <= 'Z' ? character - 'A' + 'a' : static_cast<unsigned char>(character);
}

// A run of digits, without its leading zeros.
std::string_view TakeNumber(std::string_view text, std::size_t& index) noexcept
{
    while (index < text.size() && text[index] == '0')
    {
        ++index;
    }
    const std::size_t start = index;
    while (index < text.size() && IsDigit(text[index]))
    {
        ++index;
    }
    return text.substr(start, index - start);
}

std::string_view LastPart(std::string_view path) noexcept
{
    return path.substr(path.rfind('/') + 1);
}

std::string_view ParentOf(std::string_view path) noexcept
{
    const std::size_t slash = path.rfind('/');
    return path.substr(0, slash == std::string_view::npos ? 0 : slash);
}

} // namespace

// As the content browser of the previous editor of the author (C) Brayan Rivas.
int AssetListing::CompareNatural(std::string_view left, std::string_view right) noexcept
{
    std::size_t a = 0;
    std::size_t b = 0;
    while (a < left.size() && b < right.size())
    {
        if (IsDigit(left[a]) && IsDigit(right[b]))
        {
            const std::string_view first = TakeNumber(left, a);
            const std::string_view second = TakeNumber(right, b);
            if (first.size() != second.size())
            {
                return first.size() < second.size() ? -1 : 1;
            }
            if (const int order = first.compare(second); order != 0)
            {
                return order;
            }
            continue;
        }
        const int first = Lower(left[a++]);
        const int second = Lower(right[b++]);
        if (first != second)
        {
            return first - second;
        }
    }
    return static_cast<int>(a < left.size()) - static_cast<int>(b < right.size());
}

const std::vector<AssetListItem>& AssetListing::Update(const AssetCatalogData& data, std::uint64_t generation,
                                                       const AssetQuery& query)
{
    if (generation == m_generation && query == m_query)
    {
        return m_items;
    }
    m_generation = generation;
    m_query = query;
    m_items.clear();
    m_presentTypes = 0;
    const bool isEverywhere = query.m_isFlat || !query.m_search.empty();

    if (!query.m_isFlat && query.m_type == core::AssetType::Unknown)
    {
        for (std::size_t i = 0; i < data.m_folders.size(); ++i)
        {
            const std::string_view folder = data.m_folders[i];
            const bool isShown = query.m_search.empty()
                ? ParentOf(folder) == query.m_folder
                : editorui::MatchesSearch(LastPart(folder), query.m_search);
            if (isShown)
            {
                m_items.push_back({static_cast<std::uint32_t>(i), true});
            }
        }
    }
    const std::size_t folderCount = m_items.size();
    for (std::size_t i = 0; i < data.m_entries.size(); ++i)
    {
        const AssetCatalogEntry& entry = data.m_entries[i];
        if (!isEverywhere && entry.m_folder != query.m_folder)
        {
            continue;
        }
        if (!query.m_search.empty() && !editorui::MatchesSearch(entry.m_name, query.m_search)
            && !editorui::MatchesSearch(entry.m_path, query.m_search))
        {
            continue;
        }
        m_presentTypes |= 1u << static_cast<std::uint32_t>(entry.m_type);
        if (query.m_type == core::AssetType::Unknown || entry.m_type == query.m_type)
        {
            m_items.push_back({static_cast<std::uint32_t>(i), false});
        }
    }
    // The folders are already sorted by path.
    std::sort(m_items.begin() + static_cast<std::ptrdiff_t>(folderCount), m_items.end(),
              [&data, &query](const AssetListItem& left, const AssetListItem& right) {
                  const AssetCatalogEntry& a = data.m_entries[left.m_index];
                  const AssetCatalogEntry& b = data.m_entries[right.m_index];
                  const bool isByType = query.m_isSortedByType && a.m_type != b.m_type;
                  int order = isByType ? static_cast<int>(a.m_type) - static_cast<int>(b.m_type)
                                       : CompareNatural(a.m_name, b.m_name);
                  if (order == 0)
                  {
                      order = a.m_path.compare(b.m_path);
                  }
                  // Within one type, the names stay ascending.
                  const bool isReversed = query.m_isDescending && (isByType || !query.m_isSortedByType);
                  return isReversed ? order > 0 : order < 0;
              });
    return m_items;
}

} // namespace reality::editor
