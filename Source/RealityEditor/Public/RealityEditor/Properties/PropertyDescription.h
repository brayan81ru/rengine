#pragma once

#include <RealityCore/Reflection/Metadata.h>

#include <string_view>

namespace reality::core
{
struct TypeInfo;
}

namespace reality::editor
{

// What is known of a property without any object. See IPropertySource::Describe. It lives as long as the source.
struct PropertyDescription
{
    const core::TypeInfo* m_type = nullptr; // Null: there is no such property, and the rest is empty.
    const core::Metadata* m_metadata = nullptr; // With the keys of core::PropertyMetadata. Not null if m_type is not.
    std::string_view m_name{}; // The last part of the path, or the component.

    explicit operator bool() const noexcept { return m_type != nullptr; }
};

} // namespace reality::editor
