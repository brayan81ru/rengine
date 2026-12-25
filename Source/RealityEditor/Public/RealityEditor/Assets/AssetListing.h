#pragma once

#include <RealityEditor/Assets/AssetListItem.h>
#include <RealityEditor/Assets/AssetQuery.h>

#include <cstdint>
#include <string_view>
#include <vector>

namespace reality::editor
{

struct AssetCatalogData;

// The filtered and sorted assets of a query: folders first, then in natural order ("Rock2" before "Rock10"). It is only
// computed again when the query or the catalog change, so asking in every frame costs nothing.
//
// Ownership: whoever shows it. Threads: the Game Thread.
class AssetListing
{
public:
    // generation: AssetCatalog::GetGeneration of data.
    const std::vector<AssetListItem>& Update(const AssetCatalogData& data, std::uint64_t generation,
                                             const AssetQuery& query);

    // A bit for each core::AssetType that the folder or the search has, whatever the type of the query.
    std::uint32_t GetPresentTypes() const noexcept { return m_presentTypes; }

    static int CompareNatural(std::string_view left, std::string_view right) noexcept;

private:
    std::vector<AssetListItem> m_items;
    AssetQuery m_query;
    std::uint64_t m_generation = ~std::uint64_t{0};
    std::uint32_t m_presentTypes = 0;
};

} // namespace reality::editor
