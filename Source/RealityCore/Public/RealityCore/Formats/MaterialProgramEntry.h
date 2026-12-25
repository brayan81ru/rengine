#pragma once

#include <RealityCore/Formats/MaterialEntryPoint.h>

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace reality::core
{

// The SPIR-V of an entry point of a generated shader. See MaterialSection::ProgramEntries.
//
// Sorted by entry point, without repetitions. Their ranges follow one another and cover MaterialSection::ProgramCode.
struct MaterialProgramEntry
{
    MaterialEntryPoint m_entryPoint = MaterialEntryPoint::GBuffer; // Validate it before using it as an enum.
    std::uint32_t m_reserved = 0;
    std::uint64_t m_offset = 0; // Bytes from the start of the section. A multiple of 4.
    std::uint64_t m_size = 0; // Bytes. A positive multiple of 4.
};

static_assert(sizeof(MaterialProgramEntry) == 24);
static_assert(alignof(MaterialProgramEntry) == 8);
static_assert(offsetof(MaterialProgramEntry, m_reserved) == 4);
static_assert(offsetof(MaterialProgramEntry, m_offset) == 8);
static_assert(offsetof(MaterialProgramEntry, m_size) == 16);
static_assert(std::is_trivially_copyable_v<MaterialProgramEntry> && std::is_standard_layout_v<MaterialProgramEntry>);

} // namespace reality::core
