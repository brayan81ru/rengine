#pragma once

#include <cstdint>

namespace reality::core
{

// AssetSectionRecord::m_type in a .rmat. Never reuse nor renumber a value: append.
// All have m_index zero and kFlagRequired. A file does not have both Parent and Options.
enum class MaterialSection : std::uint32_t
{
    Info = 1, // One MaterialInfo.
    Parameters = 2, // MaterialParameter[]. Absent if there are none.
    Textures = 3, // MaterialTexture[]. Absent if there are none.
    Strings = 4, // UTF-8 bytes. See FileString.
    // One AssetId: the file is an instance, and this is its master, a .rmat without Parent. Parameters and Textures
    // are then the values that replace those of the master.
    Parent = 5,
    Options = 6, // MaterialOption[]. Absent if there are none.
    // The shader of a material graph: all of them or none, but for ProgramTextures, absent without textures.
    Program = 7, // One MaterialProgramInfo.
    ProgramTextures = 8, // MaterialProgramTexture[], by name.
    ProgramEntries = 9, // MaterialProgramEntry[], by entry point.
    ProgramCode = 10, // SPIR-V, 32-bit words.
};

} // namespace reality::core
