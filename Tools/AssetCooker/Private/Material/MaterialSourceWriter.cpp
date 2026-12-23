#include <Material/MaterialSourceWriter.h>

#include <RealityCore/NodeGraph/CodeNumber.h>

#include <rapidjson/document.h>
#include <rapidjson/prettywriter.h>
#include <rapidjson/stringbuffer.h>

#include <string_view>

namespace reality::cooker
{

namespace
{

using Writer = rapidjson::PrettyWriter<rapidjson::StringBuffer>;

constexpr std::string_view kBlendModes[] = {"opaque", "masked", "blend"};
constexpr std::string_view kAddressModes[] = {"repeat", "mirroredRepeat", "clampToEdge"};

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

void Texture(Writer& writer, const SourceTexture& texture)
{
    const SourceTexture defaults;
    if (texture.addressU == defaults.addressU && texture.addressV == defaults.addressV &&
        texture.filter == defaults.filter && texture.texCoordSet == defaults.texCoordSet)
    {
        Text(writer, texture.path);
        return;
    }
    writer.StartObject();
    writer.Key("path");
    Text(writer, texture.path);
    if (texture.addressU != defaults.addressU)
    {
        writer.Key("addressU");
        Text(writer, kAddressModes[static_cast<std::size_t>(texture.addressU)]);
    }
    if (texture.addressV != defaults.addressV)
    {
        writer.Key("addressV");
        Text(writer, kAddressModes[static_cast<std::size_t>(texture.addressV)]);
    }
    if (texture.filter != defaults.filter)
    {
        writer.Key("filter");
        Text(writer, "nearest");
    }
    if (texture.texCoordSet != defaults.texCoordSet)
    {
        writer.Key("texCoord");
        writer.Uint(texture.texCoordSet);
    }
    writer.EndObject();
}

} // namespace

std::string MaterialSourceWriter::Write(const SourceMaterial& master)
{
    rapidjson::StringBuffer buffer;
    Writer writer(buffer);
    writer.SetFormatOptions(rapidjson::kFormatSingleLineArray);
    writer.StartObject();
    writer.Key("shader");
    Text(writer, master.shader);
    if (master.blendMode != core::MaterialBlendMode::Opaque)
    {
        writer.Key("blendMode");
        Text(writer, kBlendModes[static_cast<std::size_t>(master.blendMode)]);
    }
    if (master.alphaCutoff)
    {
        writer.Key("alphaCutoff");
        Number(writer, *master.alphaCutoff);
    }
    if (master.twoSided)
    {
        writer.Key("twoSided");
        writer.Bool(true);
    }
    if (!master.options.empty())
    {
        writer.Key("options");
        writer.StartObject();
        for (const MaterialOptionValue& option : master.options)
        {
            writer.Key(option.name.data(), static_cast<rapidjson::SizeType>(option.name.size()));
            writer.Uint(option.value);
        }
        writer.EndObject();
    }
    if (!master.parameters.empty())
    {
        writer.Key("parameters");
        writer.StartObject();
        for (const SourceParameter& parameter : master.parameters)
        {
            writer.Key(parameter.name.data(), static_cast<rapidjson::SizeType>(parameter.name.size()));
            if (parameter.components.size() == 1)
            {
                Number(writer, parameter.components.front());
                continue;
            }
            writer.StartArray();
            for (const float component : parameter.components)
            {
                Number(writer, component);
            }
            writer.EndArray();
        }
        writer.EndObject();
    }
    if (!master.textures.empty())
    {
        writer.Key("textures");
        writer.StartObject();
        for (const SourceTexture& texture : master.textures)
        {
            writer.Key(texture.name.data(), static_cast<rapidjson::SizeType>(texture.name.size()));
            Texture(writer, texture);
        }
        writer.EndObject();
    }
    writer.EndObject();
    return std::string(buffer.GetString(), buffer.GetSize()) + "\n";
}

} // namespace reality::cooker
