#pragma once

#include <RealityEditor/Properties/PropertyValue.h>

#include <cstdint>

namespace reality::editor
{

// The value of a property in several objects at once. See PropertyHandle::Read.
struct PropertyReading
{
    PropertyValue m_value{}; // Of the first object. Empty if one of them does not have the property.

    // Bit i: the component i of a Vector is not the same in all of them. Other kinds use bit 0. The mixedComponents of the
    // fields.
    std::uint8_t m_mixedComponents = 0;

    bool IsMixed() const noexcept { return m_mixedComponents != 0; }
};

} // namespace reality::editor
