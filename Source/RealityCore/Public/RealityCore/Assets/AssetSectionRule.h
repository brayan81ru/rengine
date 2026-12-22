#pragma once

#include <cstdint>

namespace reality::core
{

// What a format expects of a type of section that it knows. See AssetContainer::Open.
struct AssetSectionRule
{
    std::uint32_t m_type = 0; // AssetSectionRecord::m_type.
    std::uint32_t m_stride = 0; // Exact size of the element. Zero: it varies, and the format checks it.
    std::uint32_t m_indexCount = 1; // AssetSectionRecord::m_index must be smaller: the maximum of LODs, or 1.
};

} // namespace reality::core
