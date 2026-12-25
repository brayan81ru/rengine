#pragma once

#include <RealityCore/Formats/FileString.h>

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace reality::core
{

// A material shader with a value for each of its options: what decides the shaders of a material in every pass. See
// PipelineSetSection::Programs.
//
// Ordered from the most to the least used by the materials of the game, because they are created in this order, and then by
// shader and options.
struct PipelineSetProgram
{
    FileString m_shader; // MaterialShaderDesc::m_name. Not empty. One that the engine does not have is ignored.

    // Range in the Options section, sorted by name, without repeated names. All the options of the shader. The ranges follow
    // one another, in the order of the programs, and cover the section.
    std::uint32_t m_firstOption = 0;
    std::uint32_t m_optionCount = 0;
};

static_assert(sizeof(PipelineSetProgram) == 16);
static_assert(alignof(PipelineSetProgram) == 4);
static_assert(offsetof(PipelineSetProgram, m_firstOption) == 8);
static_assert(offsetof(PipelineSetProgram, m_optionCount) == 12);
static_assert(std::is_trivially_copyable_v<PipelineSetProgram> && std::is_standard_layout_v<PipelineSetProgram>);

} // namespace reality::core
