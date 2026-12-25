#pragma once

#include <RealityCore/Reflection/PropertyTarget.h>
#include <RealityEditor/Properties/PropertyDescription.h>
#include <RealityEditor/Properties/PropertyValue.h>
#include <RealityEditor/Properties/PropertyWriteResult.h>

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

namespace reality::core
{
class TypeRegistry;
}

namespace reality::engine
{
struct ComponentType;
}

namespace reality::editor
{

class IPropertySource;
struct PropertyAddress;

// What the property sources, the edit session and the commands do with values known only through reflection.
//
// Stateless. Threads: see IPropertySource.
class PropertyValues
{
public:
    PropertyValues() = delete;

    // Of a property of a struct type, or of the type itself with an empty path.
    static PropertyDescription Describe(const core::TypeInfo& type, std::string_view path) noexcept;

    // The value at path inside of object, which is of type; the object itself with an empty path.
    static core::PropertyTarget Find(const core::TypeInfo& type, void* object, std::string_view path) noexcept;

    // The archive of a value; empty if it cannot be stored.
    static std::vector<std::byte> Archive(const core::TypeRegistry& types, const core::TypeInfo& type,
                                          const void* value);

    static bool Read(const core::TypeRegistry& types, const std::vector<std::byte>& archive,
                     const core::TypeInfo& type, void* value);

    // from, to: of type.
    static bool Copy(const core::TypeRegistry& types, const core::TypeInfo& type, const void* from, void* to);

    // Writes value in target, with the mask of IPropertySource::Write.
    static PropertyWriteResult Assign(const core::TypeRegistry& types, core::PropertyTarget target,
                                      const PropertyValue& value, std::uint8_t components);

    // A component just constructed, as a value of the whole component.
    static PropertyValue MakeComponent(const engine::ComponentType& component);

    // The value of an archive, in a new copy. Empty if it cannot be read.
    static PropertyValue FromArchive(const IPropertySource& source, const PropertyAddress& address,
                                     const std::vector<std::byte>& archive);
};

} // namespace reality::editor
