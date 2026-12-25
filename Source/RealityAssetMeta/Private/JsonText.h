#pragma once

#include <rapidjson/document.h>
#include <rapidjson/prettywriter.h>
#include <rapidjson/stringbuffer.h>

#include <initializer_list>
#include <string>
#include <string_view>
#include <vector>

namespace reality::assetmeta
{

// The JSON rules that every file of this module shares: strict reading of untrusted text, and always the same layout.
class JsonText
{
public:
    using Writer = rapidjson::PrettyWriter<rapidjson::StringBuffer>;

    JsonText() = delete;

    // An object, in UTF-8 with or without BOM. false, with the reason added to errors, otherwise.
    static bool Parse(std::string_view text, rapidjson::Document& document, std::vector<std::string>& errors);

    // Whether every member of the object is one of names, and none twice. Adds an error for each one that is not.
    static bool CheckMembers(const rapidjson::Value& object, std::initializer_list<std::string_view> names,
                             const std::string& where, std::vector<std::string>& errors);

    // nullptr if the object has no member with that name.
    static const rapidjson::Value* Find(const rapidjson::Value& object, const char* name);

    static std::string_view View(const rapidjson::Value& value);
    static void Key(Writer& writer, std::string_view name);
    static void String(Writer& writer, std::string_view text);

    // The shortest text of the float that gives it back when it is read through a double.
    static void Number(Writer& writer, float value);

    // Four spaces and LF.
    static void Configure(Writer& writer);
    static std::string Take(const rapidjson::StringBuffer& buffer);
};

} // namespace reality::assetmeta
