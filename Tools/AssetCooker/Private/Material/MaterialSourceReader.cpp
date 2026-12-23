#include <Material/MaterialSourceReader.h>

#include <rapidjson/document.h>
#include <rapidjson/error/en.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <set>
#include <string>
#include <string_view>

namespace reality::cooker
{

namespace
{

using Value = rapidjson::Value;

std::string_view Text(const Value& value)
{
    return {value.GetString(), value.GetStringLength()};
}

std::string Quote(std::string_view text)
{
    return "\"" + std::string(text) + "\"";
}

// Members with different names, none with a zero character.
bool CheckKeys(const Value& object, const std::string& where, CookReport& report)
{
    std::set<std::string_view> names;
    for (const auto& member : object.GetObject())
    {
        const std::string_view name = Text(member.name);
        if (name.empty() || name.find('\0') != std::string_view::npos)
        {
            report.AddError(where + " has an empty key, or one with a zero character");
            return false;
        }
        if (!names.insert(name).second)
        {
            report.AddError(where + " has the key " + Quote(name) + " twice");
            return false;
        }
    }
    return true;
}

bool ReadString(const Value& value, const std::string& what, std::string& result, CookReport& report)
{
    if (!value.IsString() || value.GetStringLength() == 0 || Text(value).find('\0') != std::string_view::npos)
    {
        report.AddError(what + " must be a text that is not empty");
        return false;
    }
    result = Text(value);
    return true;
}

bool ReadFloat(const Value& value, float& result)
{
    if (!value.IsNumber())
    {
        return false;
    }
    const double number = value.GetDouble();
    if (!(std::abs(number) <= static_cast<double>(std::numeric_limits<float>::max())))
    {
        return false;
    }
    result = static_cast<float>(number);
    if (result == 0.0f)
    {
        result = 0.0f; // Never -0, see docs/formats/README.md.
    }
    return true;
}

// One of the texts of names, as the value of the enum at its position.
template <class Enum, std::size_t N>
bool ReadEnum(const Value& value, const std::string& what, const std::string_view (&names)[N], Enum& result,
              CookReport& report)
{
    std::string accepted;
    for (std::size_t i = 0; i < N; ++i)
    {
        if (value.IsString() && Text(value) == names[i])
        {
            result = static_cast<Enum>(i);
            return true;
        }
        accepted += (i == 0 ? "" : ", ") + Quote(names[i]);
    }
    report.AddError(what + " must be one of " + accepted);
    return false;
}

constexpr std::string_view kBlendModes[] = {"opaque", "masked", "blend"};
constexpr std::string_view kAddressModes[] = {"repeat", "mirroredRepeat", "clampToEdge"};
constexpr std::string_view kFilters[] = {"linear", "nearest"};

bool ReadParameters(const Value& object, std::vector<SourceParameter>& parameters, CookReport& report)
{
    if (!object.IsObject() || !CheckKeys(object, "\"parameters\"", report))
    {
        if (!object.IsObject())
        {
            report.AddError("\"parameters\" must be an object");
        }
        return false;
    }
    for (const auto& member : object.GetObject())
    {
        SourceParameter parameter;
        parameter.name = Text(member.name);
        const Value& value = member.value;
        bool isValid = true;
        float component = 0.0f;
        if (value.IsArray())
        {
            isValid = value.Size() >= 1 && value.Size() <= 4;
            for (rapidjson::SizeType i = 0; isValid && i < value.Size(); ++i)
            {
                isValid = ReadFloat(value[i], component);
                parameter.components.push_back(component);
            }
        }
        else
        {
            isValid = ReadFloat(value, component);
            parameter.components.push_back(component);
        }
        if (!isValid)
        {
            report.AddError("the parameter " + Quote(parameter.name) +
                            " must be a number, or an array of 2 to 4 numbers, that fit in a float");
            return false;
        }
        parameters.push_back(std::move(parameter));
    }
    return true;
}

bool ReadTexture(const Value& value, SourceTexture& texture, CookReport& report)
{
    const std::string what = "the texture " + Quote(texture.name);
    if (value.IsString())
    {
        return ReadString(value, what, texture.path, report);
    }
    if (!value.IsObject())
    {
        report.AddError(what + " must be the path of a .dds, or an object with its \"path\"");
        return false;
    }
    if (!CheckKeys(value, what, report))
    {
        return false;
    }
    for (const auto& member : value.GetObject())
    {
        const std::string_view key = Text(member.name);
        const std::string where = "\"" + std::string(key) + "\" of " + what;
        bool isValid = true;
        if (key == "path")
        {
            isValid = ReadString(member.value, where, texture.path, report);
        }
        else if (key == "addressU")
        {
            isValid = ReadEnum(member.value, where, kAddressModes, texture.addressU, report);
        }
        else if (key == "addressV")
        {
            isValid = ReadEnum(member.value, where, kAddressModes, texture.addressV, report);
        }
        else if (key == "filter")
        {
            isValid = ReadEnum(member.value, where, kFilters, texture.filter, report);
        }
        else if (key == "texCoord")
        {
            isValid = member.value.IsUint() && member.value.GetUint() <= 1;
            if (isValid)
            {
                texture.texCoordSet = static_cast<std::uint8_t>(member.value.GetUint());
            }
            else
            {
                report.AddError(where + " must be 0 or 1");
            }
        }
        else
        {
            report.AddError(what + " has the unknown key " + Quote(key));
            isValid = false;
        }
        if (!isValid)
        {
            return false;
        }
    }
    if (texture.path.empty())
    {
        report.AddError(what + " has no \"path\"");
        return false;
    }
    return true;
}

bool ReadTextures(const Value& object, std::vector<SourceTexture>& textures, CookReport& report)
{
    if (!object.IsObject())
    {
        report.AddError("\"textures\" must be an object");
        return false;
    }
    if (!CheckKeys(object, "\"textures\"", report))
    {
        return false;
    }
    for (const auto& member : object.GetObject())
    {
        SourceTexture texture;
        texture.name = Text(member.name);
        if (!ReadTexture(member.value, texture, report))
        {
            return false;
        }
        textures.push_back(std::move(texture));
    }
    return true;
}

bool ReadOptions(const Value& object, std::vector<MaterialOptionValue>& options, CookReport& report)
{
    if (!object.IsObject())
    {
        report.AddError("\"options\" must be an object");
        return false;
    }
    if (!CheckKeys(object, "\"options\"", report))
    {
        return false;
    }
    for (const auto& member : object.GetObject())
    {
        if (!member.value.IsUint())
        {
            report.AddError("the option " + Quote(Text(member.name)) + " must be a whole number, not negative");
            return false;
        }
        options.push_back({std::string(Text(member.name)), member.value.GetUint()});
    }
    return true;
}

bool ReadMember(std::string_view key, const Value& value, SourceMaterial& material, CookReport& report)
{
    if (key == "parameters")
    {
        return ReadParameters(value, material.parameters, report);
    }
    if (key == "textures")
    {
        return ReadTextures(value, material.textures, report);
    }
    if (key == "alphaCutoff")
    {
        float cutoff = 0.0f;
        if (!ReadFloat(value, cutoff) || cutoff < 0.0f)
        {
            report.AddError("\"alphaCutoff\" must be a number, not negative");
            return false;
        }
        material.alphaCutoff = cutoff;
        return true;
    }
    const bool isMasterKey = key == "shader" || key == "blendMode" || key == "twoSided" || key == "options";
    if (material.isInstance)
    {
        if (key == "parent")
        {
            return ReadString(value, "\"parent\"", material.parent, report);
        }
        if (isMasterKey)
        {
            report.AddError("an instance cannot change " + Quote(key) + ": it is that of its master");
            return false;
        }
    }
    else
    {
        if (key == "shader")
        {
            return ReadString(value, "\"shader\"", material.shader, report);
        }
        if (key == "blendMode")
        {
            return ReadEnum(value, "\"blendMode\"", kBlendModes, material.blendMode, report);
        }
        if (key == "twoSided")
        {
            if (!value.IsBool())
            {
                report.AddError("\"twoSided\" must be true or false");
                return false;
            }
            material.twoSided = value.GetBool();
            return true;
        }
        if (key == "options")
        {
            return ReadOptions(value, material.options, report);
        }
        if (key == "parent")
        {
            report.AddError("a .rmaterial is a master and has no \"parent\": an instance is a .rmatinst");
            return false;
        }
    }
    report.AddError("unknown key " + Quote(key));
    return false;
}

} // namespace

std::optional<SourceMaterial> MaterialSourceReader::Read(std::span<const std::byte> text, bool isInstance,
                                                         CookReport& report)
{
    std::string_view json(reinterpret_cast<const char*>(text.data()), text.size());
    if (json.starts_with("\xEF\xBB\xBF")) // The byte order mark that some editors write.
    {
        json.remove_prefix(3);
    }
    // The parser would take it for the end of the text, and ignore what follows.
    if (json.find('\0') != std::string_view::npos)
    {
        report.AddError("the file has a zero byte: it must be JSON in UTF-8");
        return std::nullopt;
    }

    // Iterative, so that deep nesting does not overflow the stack.
    rapidjson::Document document;
    document.Parse<rapidjson::kParseIterativeFlag | rapidjson::kParseValidateEncodingFlag |
                   rapidjson::kParseFullPrecisionFlag>(json.data(), json.size());
    if (document.HasParseError())
    {
        const std::string_view before = json.substr(0, std::min(document.GetErrorOffset(), json.size()));
        const auto line = 1 + std::count(before.begin(), before.end(), '\n');
        report.AddError("not valid JSON, at line " + std::to_string(line) + ": " +
                        rapidjson::GetParseError_En(document.GetParseError()));
        return std::nullopt;
    }
    if (!document.IsObject())
    {
        report.AddError("the file must be a JSON object");
        return std::nullopt;
    }
    if (!CheckKeys(document, "the file", report))
    {
        return std::nullopt;
    }

    SourceMaterial material;
    material.isInstance = isInstance;
    bool isValid = true;
    for (const auto& member : document.GetObject())
    {
        // Every wrong key is reported, not only the first.
        isValid = ReadMember(Text(member.name), member.value, material, report) && isValid;
    }
    if (isValid && isInstance && material.parent.empty())
    {
        report.AddError("an instance needs a \"parent\"");
        isValid = false;
    }
    if (isValid && !isInstance && material.shader.empty())
    {
        report.AddError("a material needs a \"shader\"");
        isValid = false;
    }
    return isValid ? std::optional<SourceMaterial>(std::move(material)) : std::nullopt;
}

} // namespace reality::cooker
