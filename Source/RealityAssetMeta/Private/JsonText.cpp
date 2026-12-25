#include <JsonText.h>

#include <RealityCore/NodeGraph/CodeNumber.h>

#include <rapidjson/error/en.h>

#include <algorithm>

namespace reality::assetmeta
{

bool JsonText::Parse(std::string_view text, rapidjson::Document& document, std::vector<std::string>& errors)
{
    if (text.starts_with("\xEF\xBB\xBF"))
    {
        text.remove_prefix(3);
    }
    // A zero byte would end the text early.
    if (text.find('\0') != std::string_view::npos)
    {
        errors.emplace_back("not valid JSON: it has a zero byte");
        return false;
    }
    // Iterative, so that deep nesting does not overflow the stack.
    document.Parse<rapidjson::kParseIterativeFlag | rapidjson::kParseValidateEncodingFlag |
                   rapidjson::kParseFullPrecisionFlag>(text.data(), text.size());
    if (document.HasParseError())
    {
        errors.push_back(std::string("not valid JSON: ") + rapidjson::GetParseError_En(document.GetParseError()));
        return false;
    }
    if (!document.IsObject())
    {
        errors.emplace_back("not a JSON object");
        return false;
    }
    return true;
}

bool JsonText::CheckMembers(const rapidjson::Value& object, std::initializer_list<std::string_view> names,
                            const std::string& where, std::vector<std::string>& errors)
{
    bool isValid = true;
    std::vector<std::string_view> found;
    for (const auto& member : object.GetObject())
    {
        const std::string_view name = View(member.name);
        const bool isRepeated = std::find(found.begin(), found.end(), name) != found.end();
        if (isRepeated || std::find(names.begin(), names.end(), name) == names.end())
        {
            errors.push_back(where + (isRepeated ? "repeated key \"" : "unknown key \"") + std::string(name) + "\"");
            isValid = false;
        }
        found.push_back(name);
    }
    return isValid;
}

const rapidjson::Value* JsonText::Find(const rapidjson::Value& object, const char* name)
{
    const auto found = object.FindMember(name);
    return found != object.MemberEnd() ? &found->value : nullptr;
}

std::string_view JsonText::View(const rapidjson::Value& value)
{
    return {value.GetString(), value.GetStringLength()};
}

void JsonText::Key(Writer& writer, std::string_view name)
{
    writer.Key(name.data(), static_cast<rapidjson::SizeType>(name.size()));
}

void JsonText::String(Writer& writer, std::string_view text)
{
    writer.String(text.data(), static_cast<rapidjson::SizeType>(text.size()));
}

void JsonText::Number(Writer& writer, float value)
{
    std::string text = core::CodeNumber::Format(value);
    rapidjson::Document read;
    read.Parse<rapidjson::kParseFullPrecisionFlag>(text.data(), text.size());
    if (read.HasParseError() || static_cast<float>(read.GetDouble()) != value)
    {
        text = core::CodeNumber::Format(static_cast<double>(value));
    }
    writer.RawValue(text.data(), text.size(), rapidjson::kNumberType);
}

void JsonText::Configure(Writer& writer)
{
    writer.SetIndent(' ', 4);
}

std::string JsonText::Take(const rapidjson::StringBuffer& buffer)
{
    return std::string(buffer.GetString(), buffer.GetSize()) + "\n";
}

} // namespace reality::assetmeta
