#pragma once

#include <RealityCore/Reflection/PropertyInfo.h>

#include <cstdint>

namespace reality::core
{

// A property of a parsed schema.
struct ArchiveSchemaProperty
{
    std::uint32_t m_typeIndex = 0; // Into the types of the schema.
    const PropertyInfo* m_live = nullptr; // Where to load it. Null: skip it.
    // Set instead of m_live if the program has a property with this name but another type.
    const PropertyInfo* m_retyped = nullptr;
};

} // namespace reality::core
