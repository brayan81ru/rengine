#pragma once

#include <RealityCore/Reflection/TypeInfo.h>
#include <RealityCore/Serialization/ArchiveTypeRecord.h>

#include "Serialization/ArchiveSchemaProperty.h"

#include <cstdint>
#include <vector>

namespace reality::core
{

// A type of a parsed schema.
struct ArchiveSchemaType
{
    ArchiveTypeRecord m_record;
    // Null if the program has no compatible type with this id.
    const TypeInfo* m_live = nullptr;
    std::uint32_t m_elementIndex = 0; // Enum, Vector and Array.
    std::uint64_t m_minSize = 0; // Fewest bytes a value takes, saturated. Zero: it has no data.
    std::uint32_t m_height = 0; // Struct: levels of structs nested by value, itself included.
    // Struct: the properties that have data, somewhere to go or a change to report, in file order.
    std::vector<ArchiveSchemaProperty> m_properties;
};

} // namespace reality::core
