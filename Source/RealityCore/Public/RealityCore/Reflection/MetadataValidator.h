#pragma once

#include <RealityCore/Reflection/MetadataIssue.h>

#include <vector>

namespace reality::core
{

struct TypeInfo;

// Checks the metadata of a type for the editor, for the test that fails when a component has none.
//
// It reports: an unknown key, a value of the wrong type, DisplayName or Tooltip missing, a key that does not fit the kind
// of the property, inverted or incomplete ranges, a condition that is not valid, and a default value out of
// [Min, Max]. Structs are checked inside, except those that the editor draws as one value: with a key of the group
// "Meaning" in the property, or without any property with metadata, such as AssetId.
//
// Stateless.
class MetadataValidator
{
public:
    MetadataValidator() = delete;

    // type: a Struct. defaults: an object of that type, just constructed.
    static std::vector<MetadataIssue> Validate(const TypeInfo& type, const void* defaults);
};

} // namespace reality::core
