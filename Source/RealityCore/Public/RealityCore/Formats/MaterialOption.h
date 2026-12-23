#pragma once

#include <RealityCore/Formats/FileString.h>

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace reality::core
{

// Value of a static option of the shader: MaterialSection::Options of a .rmat, the section 6, which Ticket 8.2 adds.
//
// Sorted by name, in byte order, without repeated names. An option that the shader has and the file does not has its
// default value; one that the shader does not have, or a value out of its range, is ignored with a warning.
struct MaterialOption
{
    FileString m_name; // Not empty. MaterialOptionDesc::m_name.
    std::uint32_t m_value = 0;
};

static_assert(sizeof(MaterialOption) == 12);
static_assert(alignof(MaterialOption) == 4);
static_assert(offsetof(MaterialOption, m_value) == 8);
static_assert(std::is_trivially_copyable_v<MaterialOption> && std::is_standard_layout_v<MaterialOption>);

} // namespace reality::core
