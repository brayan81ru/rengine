#pragma once

#include <cstdint>

namespace reality::core
{

// AssetSectionRecord::m_type in a pipeline set. Never reuse nor renumber a value: append.
// All have m_index zero and kFlagRequired.
enum class PipelineSetSection : std::uint32_t
{
    Programs = 1, // PipelineSetProgram[], without repetitions. At least one: without programs there is no file.
    Options = 2, // MaterialOption[], see PipelineSetProgram. Absent if there are none.
    Strings = 3, // UTF-8 bytes. See FileString.
};

} // namespace reality::core
