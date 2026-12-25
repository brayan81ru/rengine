#pragma once

#include <RealityCore/Formats/AssetType.h>

#include <string>

namespace reality::editor
{

// What an AssetListing shows.
struct AssetQuery
{
    std::string m_folder{}; // Empty: the root.
    std::string m_search{}; // Not empty: every folder is searched.
    core::AssetType m_type = core::AssetType::Unknown; // Unknown: every type.
    bool m_isFlat = false; // Every folder, and no folder items: for a picker.
    bool m_isSortedByType = false;
    bool m_isDescending = false;

    friend bool operator==(const AssetQuery&, const AssetQuery&) = default;
};

} // namespace reality::editor
