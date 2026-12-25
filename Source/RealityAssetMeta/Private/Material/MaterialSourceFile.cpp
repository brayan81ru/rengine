#include <RealityAssetMeta/Material/MaterialSourceFile.h>

#include <RealityCore/NodeGraph/CodeNumber.h>

#include <rapidjson/document.h>
#include <rapidjson/error/en.h>
#include <rapidjson/prettywriter.h>
#include <rapidjson/stringbuffer.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <set>

namespace reality::assetmeta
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
bool CheckKeys(const Value& object, const std::string& where, std::vector<std::string>& errors)
{
    std::set<std::string_view> names;
    for (const auto& member : object.GetObject())
    {
        const std::string_view name = Text(member.name);
        if (name.empty() || name.find('\0') != std::string_view::npos)
        {
            errors.push_back(where + " has an empty key, or one with a zero character");
            return false;
        }
        if (!names.insert(name).second)
        {
            errors.push_back(where + " has the key " + Quote(name) + " twice");
            return false;
        }
    }
    return true;
}

bool ReadString(const Value& value, const std::string& what, std::string& result, std::vector<std::string>& errors)
{
    if (!value.IsString() || value.GetStringLength() == 0 || Text(value).find('\0') != std::string_view::npos)
    {
        errors.push_back(what + " must be a text that is not empty");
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
              std::vector<std::string>& errors)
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
    errors.push_back(what + " must be one of " + accepted);
    return false;
}

constexpr std::string_view kBlendModes[] = {"opaque", "masked", "blend"};
constexpr std::string_view kAddressModes[] = {"repeat", "mirroredRepeat", "clampToEdge"};
constexpr std::string_view kFilters[] = {"linear", "nearest"};

bool ReadParameters(const Value& object, std::vector<MaterialSourceParameter>& parameters,
                    std::vector<std::string>& errors)
{
    if (!object.IsObject() || !CheckKeys(object, "\"parameters\"", errors))
    {
        if (!object.IsObject())
        {
            errors.push_back("\"parameters\" must be an object");
        }
        return false;
    }
    for (const auto& member : object.GetObject())
    {
        MaterialSourceParameter parameter;
        parameter.m_name = Text(member.name);
        const Value& value = member.value;
        bool isValid = true;
        if (value.IsArray())
        {
            isValid = value.Size() >= 1 && value.Size() <= 4;
            parameter.m_count = value.Size();
            for (rapidjson::SizeType i = 0; isValid && i < value.Size(); ++i)
            {
                isValid = ReadFloat(value[i], parameter.m_value[i]);
            }
        }
        else
        {
            isValid = ReadFloat(value, parameter.m_value[0]);
        }
        if (!isValid)
        {
            errors.push_back("the parameter " + Quote(parameter.m_name) +
                             " must be a number, or an array of 2 to 4 numbers, that fit in a float");
            return false;
        }
        parameters.push_back(std::move(parameter));
    }
    return true;
}

bool ReadTexture(const Value& value, MaterialSourceTexture& texture, std::vector<std::string>& errors)
{
    const std::string what = "the texture " + Quote(texture.m_name);
    if (value.IsString())
    {
        return ReadString(value, what, texture.m_path, errors);
    }
    if (!value.IsObject())
    {
        errors.push_back(what + " must be the path of a .dds, or an object with its \"path\"");
        return false;
    }
    if (!CheckKeys(value, what, errors))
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
            isValid = ReadString(member.value, where, texture.m_path, errors);
        }
        else if (key == "addressU")
        {
            isValid = ReadEnum(member.value, where, kAddressModes, texture.m_addressU, errors);
        }
        else if (key == "addressV")
        {
            isValid = ReadEnum(member.value, where, kAddressModes, texture.m_addressV, errors);
        }
        else if (key == "filter")
        {
            isValid = ReadEnum(member.value, where, kFilters, texture.m_filter, errors);
        }
        else if (key == "texCoord")
        {
            isValid = member.value.IsUint() && member.value.GetUint() <= 1;
            if (isValid)
            {
                texture.m_texCoordSet = static_cast<std::uint8_t>(member.value.GetUint());
            }
            else
            {
                errors.push_back(where + " must be 0 or 1");
            }
        }
        else
        {
            errors.push_back(what + " has the unknown key " + Quote(key));
            isValid = false;
        }
        if (!isValid)
        {
            return false;
        }
    }
    if (texture.m_path.empty())
    {
        errors.push_back(what + " has no \"path\"");
        return false;
    }
    return true;
}

bool ReadTextures(const Value& object, std::vector<MaterialSourceTexture>& textures, std::vector<std::string>& errors)
{
    if (!object.IsObject())
    {
        errors.push_back("\"textures\" must be an object");
        return false;
    }
    if (!CheckKeys(object, "\"textures\"", errors))
    {
        return false;
    }
    for (const auto& member : object.GetObject())
    {
        MaterialSourceTexture texture;
        texture.m_name = Text(member.name);
        if (!ReadTexture(member.value, texture, errors))
        {
            return false;
        }
        textures.push_back(std::move(texture));
    }
    return true;
}

bool ReadOptions(const Value& object, std::vector<MaterialSourceOption>& options, std::vector<std::string>& errors)
{
    if (!object.IsObject())
    {
        errors.push_back("\"options\" must be an object");
        return false;
    }
    if (!CheckKeys(object, "\"options\"", errors))
    {
        return false;
    }
    for (const auto& member : object.GetObject())
    {
        if (!member.value.IsUint())
        {
            errors.push_back("the option " + Quote(Text(member.name)) + " must be a whole number, not negative");
            return false;
        }
        options.push_back({std::string(Text(member.name)), member.value.GetUint()});
    }
    return true;
}

bool ReadMember(std::string_view key, const Value& value, MaterialSource& material, std::vector<std::string>& errors)
{
    if (key == "parameters")
    {
        return ReadParameters(value, material.m_parameters, errors);
    }
    if (key == "textures")
    {
        return ReadTextures(value, material.m_textures, errors);
    }
    if (key == "alphaCutoff")
    {
        float cutoff = 0.0f;
        if (!ReadFloat(value, cutoff) || cutoff < 0.0f)
        {
            errors.push_back("\"alphaCutoff\" must be a number, not negative");
            return false;
        }
        material.m_alphaCutoff = cutoff;
        return true;
    }
    const bool isMasterKey = key == "shader" || key == "blendMode" || key == "twoSided" || key == "options";
    if (material.m_isInstance)
    {
        if (key == "parent")
        {
            return ReadString(value, "\"parent\"", material.m_parent, errors);
        }
        if (isMasterKey)
        {
            errors.push_back("an instance cannot change " + Quote(key) + ": it is that of its master");
            return false;
        }
    }
    else
    {
        if (key == "shader")
        {
            return ReadString(value, "\"shader\"", material.m_shader, errors);
        }
        if (key == "blendMode")
        {
            return ReadEnum(value, "\"blendMode\"", kBlendModes, material.m_blendMode, errors);
        }
        if (key == "twoSided")
        {
            if (!value.IsBool())
            {
                errors.push_back("\"twoSided\" must be true or false");
                return false;
            }
            material.m_twoSided = value.GetBool();
            return true;
        }
        if (key == "options")
        {
            return ReadOptions(value, material.m_options, errors);
        }
        if (key == "parent")
        {
            errors.push_back("a .rmaterial is a master and has no \"parent\": an instance is a .rmatinst");
            return false;
        }
    }
    errors.push_back("unknown key " + Quote(key));
    return false;
}

using Writer = rapidjson::PrettyWriter<rapidjson::StringBuffer>;

void Text(Writer& writer, std::string_view value)
{
    writer.String(value.data(), static_cast<rapidjson::SizeType>(value.size()));
}

// The shortest text of the float, unless reading it through a double would change it.
void Number(Writer& writer, float value)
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

void Texture(Writer& writer, const MaterialSourceTexture& texture)
{
    const MaterialSourceTexture defaults;
    if (texture.m_addressU == defaults.m_addressU && texture.m_addressV == defaults.m_addressV &&
        texture.m_filter == defaults.m_filter && texture.m_texCoordSet == defaults.m_texCoordSet)
    {
        Text(writer, texture.m_path);
        return;
    }
    writer.StartObject();
    writer.Key("path");
    Text(writer, texture.m_path);
    if (texture.m_addressU != defaults.m_addressU)
    {
        writer.Key("addressU");
        Text(writer, kAddressModes[static_cast<std::size_t>(texture.m_addressU)]);
    }
    if (texture.m_addressV != defaults.m_addressV)
    {
        writer.Key("addressV");
        Text(writer, kAddressModes[static_cast<std::size_t>(texture.m_addressV)]);
    }
    if (texture.m_filter != defaults.m_filter)
    {
        writer.Key("filter");
        Text(writer, "nearest");
    }
    if (texture.m_texCoordSet != defaults.m_texCoordSet)
    {
        writer.Key("texCoord");
        writer.Uint(texture.m_texCoordSet);
    }
    writer.EndObject();
}

} // namespace

std::optional<MaterialSource> MaterialSourceFile::Read(std::string_view text, bool isInstance,
                                                       std::vector<std::string>& errors)
{
    std::string_view json = text;
    if (json.starts_with("\xEF\xBB\xBF")) // The byte order mark that some editors write.
    {
        json.remove_prefix(3);
    }
    // The parser would take it for the end of the text, and ignore what follows.
    if (json.find('\0') != std::string_view::npos)
    {
        errors.push_back("the file has a zero byte: it must be JSON in UTF-8");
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
        errors.push_back("not valid JSON, at line " + std::to_string(line) + ": " +
                         rapidjson::GetParseError_En(document.GetParseError()));
        return std::nullopt;
    }
    if (!document.IsObject())
    {
        errors.push_back("the file must be a JSON object");
        return std::nullopt;
    }
    if (!CheckKeys(document, "the file", errors))
    {
        return std::nullopt;
    }

    MaterialSource material;
    material.m_isInstance = isInstance;
    bool isValid = true;
    for (const auto& member : document.GetObject())
    {
        // Every wrong key is reported, not only the first.
        isValid = ReadMember(Text(member.name), member.value, material, errors) && isValid;
    }
    if (isValid && isInstance && material.m_parent.empty())
    {
        errors.push_back("an instance needs a \"parent\"");
        isValid = false;
    }
    if (isValid && !isInstance && material.m_shader.empty())
    {
        errors.push_back("a material needs a \"shader\"");
        isValid = false;
    }
    return isValid ? std::optional<MaterialSource>(std::move(material)) : std::nullopt;
}

std::string MaterialSourceFile::Write(const MaterialSource& source)
{
    rapidjson::StringBuffer buffer;
    Writer writer(buffer);
    writer.SetFormatOptions(rapidjson::kFormatSingleLineArray);
    writer.StartObject();
    if (source.m_isInstance)
    {
        writer.Key("parent");
        Text(writer, source.m_parent);
    }
    else
    {
        writer.Key("shader");
        Text(writer, source.m_shader);
        if (source.m_blendMode != core::MaterialBlendMode::Opaque)
        {
            writer.Key("blendMode");
            Text(writer, kBlendModes[static_cast<std::size_t>(source.m_blendMode)]);
        }
    }
    if (source.m_alphaCutoff)
    {
        writer.Key("alphaCutoff");
        Number(writer, *source.m_alphaCutoff);
    }
    if (!source.m_isInstance && source.m_twoSided)
    {
        writer.Key("twoSided");
        writer.Bool(true);
    }
    if (!source.m_isInstance && !source.m_options.empty())
    {
        writer.Key("options");
        writer.StartObject();
        for (const MaterialSourceOption& option : source.m_options)
        {
            writer.Key(option.m_name.data(), static_cast<rapidjson::SizeType>(option.m_name.size()));
            writer.Uint(option.m_value);
        }
        writer.EndObject();
    }
    if (!source.m_parameters.empty())
    {
        writer.Key("parameters");
        writer.StartObject();
        for (const MaterialSourceParameter& parameter : source.m_parameters)
        {
            writer.Key(parameter.m_name.data(), static_cast<rapidjson::SizeType>(parameter.m_name.size()));
            if (parameter.m_count == 1)
            {
                Number(writer, parameter.m_value[0]);
                continue;
            }
            writer.StartArray();
            for (std::uint32_t i = 0; i < parameter.m_count && i < parameter.m_value.size(); ++i)
            {
                Number(writer, parameter.m_value[i]);
            }
            writer.EndArray();
        }
        writer.EndObject();
    }
    if (!source.m_textures.empty())
    {
        writer.Key("textures");
        writer.StartObject();
        for (const MaterialSourceTexture& texture : source.m_textures)
        {
            writer.Key(texture.m_name.data(), static_cast<rapidjson::SizeType>(texture.m_name.size()));
            Texture(writer, texture);
        }
        writer.EndObject();
    }
    writer.EndObject();
    return std::string(buffer.GetString(), buffer.GetSize()) + "\n";
}

} // namespace reality::assetmeta
