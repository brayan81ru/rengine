#pragma once

#include <RealityCore/Reflection/PropertyTarget.h>

#include <string_view>

namespace reality::core
{

struct TypeInfo;

// Finds a value by the names of the properties that lead to it, separated by dots: "Local.Position". It goes only
// through structs: an array is a value as a whole, because its elements have no identity.
//
// Paths are stored in files, so the name of a property that can be in one must not have dots.
//
// Stateless. Whoever calls synchronizes the access to the object.
class PropertyPath
{
public:
    PropertyPath() = delete;

    // type: a Struct. object: of that type. Deprecated properties are not found, and neither is an empty path.
    static PropertyTarget Find(const TypeInfo& type, void* object, std::string_view path) noexcept;
};

} // namespace reality::core
