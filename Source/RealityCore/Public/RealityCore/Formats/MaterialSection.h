#pragma once

#include <cstdint>

namespace reality::core
{

// AssetSectionRecord::m_type in a .rmat. Never reuse nor renumber a value: append.
// All have m_index zero and kFlagRequired.
enum class MaterialSection : std::uint32_t
{
    Info = 1, // One MaterialInfo.
    Parameters = 2, // MaterialParameter[]. Absent if there are none.
    Textures = 3, // MaterialTexture[]. Absent if there are none.
    Strings = 4, // UTF-8 bytes. See FileString.
};

} // namespace reality::core
