#pragma once

#include <JsonText.h>

#include <string>
#include <vector>

namespace reality::core
{
struct TypeInfo;
}

namespace reality::assetmeta
{

// Reflected settings as JSON: a struct is an object with the names of its properties, an enum the name of its value and
// an array a list.
class SettingsJson
{
public:
    SettingsJson() = delete;

    // object: of that type. A property without member keeps its value. path: of the value, for the messages.
    static bool Read(const core::TypeInfo& type, const rapidjson::Value& value, void* object, const std::string& path,
                     std::vector<std::string>& errors);

    // defaults: an object of the same type, whose equal properties are left out, and which may be modified; nullptr: all
    // are written.
    static void Write(JsonText::Writer& writer, const core::TypeInfo& type, const void* object, void* defaults);
};

} // namespace reality::assetmeta
