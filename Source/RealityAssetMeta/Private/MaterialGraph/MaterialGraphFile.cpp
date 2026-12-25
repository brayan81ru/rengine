#include <RealityAssetMeta/MaterialGraph/MaterialGraphFile.h>

#include "JsonText.h"

#include <RealityAssetMeta/MaterialGraph/MaterialNodeLibrary.h>
#include <RealityCore/NodeGraph/CodeNumber.h>
#include <RealityCore/NodeGraph/NodeGraphData.h>
#include <RealityCore/NodeGraph/NodeGraphSerializer.h>
#include <RealityCore/NodeGraph/NodeType.h>
#include <RealityCore/Reflection/PropertyMetadata.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <utility>

namespace reality::assetmeta
{

namespace
{

using Value = rapidjson::Value;
using Writer = JsonText::Writer;
using Errors = std::vector<std::string>;
using core::GraphValueType;
using Keys = core::PropertyMetadata;

constexpr std::array<std::string_view, 3> kBlendModes{"opaque", "masked", "blend"};
constexpr std::array<std::string_view, 3> kAddressModes{"repeat", "mirroredRepeat", "clampToEdge"};
constexpr std::array<std::string_view, 2> kFilters{"linear", "nearest"};
constexpr std::array<std::string_view, 3> kUsages{"color", "data", "normal"};

enum class MetadataKind : std::uint8_t
{
    Text,
    Flag,
    Number,
};

struct MetadataKey
{
    std::string_view m_json{};
    std::string_view m_key{};
    MetadataKind m_kind = MetadataKind::Text;
};

// In the order in which they are written. The textures only have the first three.
constexpr std::array<MetadataKey, 11> kMetadata{{
    {"displayName", Keys::kDisplayName, MetadataKind::Text},
    {"tooltip", Keys::kTooltip, MetadataKind::Text},
    {"category", Keys::kCategory, MetadataKind::Text},
    {"unit", Keys::kUnit, MetadataKind::Text},
    {"color", Keys::kColor, MetadataKind::Flag},
    {"min", Keys::kMin, MetadataKind::Number},
    {"max", Keys::kMax, MetadataKind::Number},
    {"softMin", Keys::kSoftMin, MetadataKind::Number},
    {"softMax", Keys::kSoftMax, MetadataKind::Number},
    {"step", Keys::kStep, MetadataKind::Number},
    {"logarithmic", Keys::kLogarithmic, MetadataKind::Flag},
}};
constexpr std::size_t kTextureMetadataCount = 3;

constexpr std::string_view kBase64 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

std::string EncodeBase64(const std::vector<std::uint8_t>& bytes)
{
    std::string text;
    for (std::size_t i = 0; i < bytes.size(); i += 3)
    {
        const std::size_t count = std::min<std::size_t>(3, bytes.size() - i);
        std::uint32_t group = 0;
        for (std::size_t k = 0; k < 3; ++k)
        {
            group = (group << 8) | (k < count ? bytes[i + k] : 0u);
        }
        for (std::size_t k = 0; k < 4; ++k)
        {
            text += k <= count ? kBase64[(group >> (18 - 6 * k)) & 63] : '=';
        }
    }
    return text;
}

// false if it is not the text that EncodeBase64 writes.
bool DecodeBase64(std::string_view text, std::vector<std::uint8_t>& bytes)
{
    std::uint32_t group = 0;
    int bits = 0;
    for (const char c : text)
    {
        if (c == '=')
        {
            break;
        }
        const std::size_t digit = kBase64.find(c);
        if (digit == std::string_view::npos)
        {
            return false;
        }
        group = (group << 6) | static_cast<std::uint32_t>(digit);
        bits += 6;
        if (bits >= 8)
        {
            bits -= 8;
            bytes.push_back(static_cast<std::uint8_t>(group >> bits));
        }
    }
    return EncodeBase64(bytes) == text;
}

bool Fail(Errors& errors, std::string message)
{
    errors.push_back(std::move(message));
    return false;
}

bool ReadFloat(const Value& value, float& result)
{
    if (!value.IsNumber() || !(std::abs(value.GetDouble()) <= static_cast<double>(std::numeric_limits<float>::max())))
    {
        return false;
    }
    result = static_cast<float>(value.GetDouble());
    return true;
}

bool ReadFloats(const Value* value, std::span<float> result)
{
    if (value == nullptr || !value->IsArray() || value->Size() != result.size())
    {
        return false;
    }
    for (rapidjson::SizeType i = 0; i < value->Size(); ++i)
    {
        if (!ReadFloat((*value)[i], result[i]))
        {
            return false;
        }
    }
    return true;
}

bool ReadText(const Value* value, std::string& result)
{
    if (value == nullptr || !value->IsString() || JsonText::View(*value).find('\0') != std::string_view::npos)
    {
        return false;
    }
    result = JsonText::View(*value);
    return true;
}

bool ReadId(const Value* value, std::uint32_t& result)
{
    if (value == nullptr || !value->IsUint())
    {
        return false;
    }
    result = value->GetUint();
    return true;
}

template <std::size_t N>
bool ReadEnum(const Value& value, const std::array<std::string_view, N>& names, std::size_t& result)
{
    for (std::size_t i = 0; i < N; ++i)
    {
        if (value.IsString() && JsonText::View(value) == names[i])
        {
            result = i;
            return true;
        }
    }
    return false;
}

// An optional list of objects. read is called for each one.
template <class Read>
bool ReadList(const Value& document, const char* key, Errors& errors, const Read& read)
{
    const Value* const list = JsonText::Find(document, key);
    if (list == nullptr)
    {
        return true;
    }
    if (!list->IsArray())
    {
        return Fail(errors, "\"" + std::string(key) + "\" must be an array");
    }
    for (const Value& element : list->GetArray())
    {
        if (!element.IsObject())
        {
            return Fail(errors, "the elements of \"" + std::string(key) + "\" must be objects");
        }
        if (!read(element))
        {
            return false;
        }
    }
    return true;
}

bool ReadMetadata(const Value& object, std::size_t count, core::Metadata& metadata, Errors& errors)
{
    for (std::size_t i = 0; i < count; ++i)
    {
        const MetadataKey& key = kMetadata[i];
        const Value* const value = JsonText::Find(object, std::string(key.m_json).c_str());
        if (value == nullptr)
        {
            continue;
        }
        const std::string where = "\"" + std::string(key.m_json) + "\"";
        if (key.m_kind == MetadataKind::Text)
        {
            std::string text;
            if (!ReadText(value, text))
            {
                return Fail(errors, where + " must be a text");
            }
            metadata.emplace(key.m_key, std::move(text));
        }
        else if (key.m_kind == MetadataKind::Flag)
        {
            if (!value->IsBool())
            {
                return Fail(errors, where + " must be true or false");
            }
            metadata.emplace(key.m_key, value->GetBool());
        }
        else
        {
            if (!value->IsNumber() || !std::isfinite(value->GetDouble()))
            {
                return Fail(errors, where + " must be a number");
            }
            metadata.emplace(key.m_key, value->GetDouble());
        }
    }
    return true;
}

bool ReadParameter(const Value& object, MaterialGraphSource& source, Errors& errors)
{
    MaterialGraphParameter parameter;
    if (!JsonText::CheckMembers(object,
                                {"name", "value", "displayName", "tooltip", "category", "unit", "color", "min", "max",
                                 "softMin", "softMax", "step", "logarithmic"},
                                "parameter: ", errors))
    {
        return false;
    }
    if (!ReadText(JsonText::Find(object, "name"), parameter.m_desc.m_name) || parameter.m_desc.m_name.empty())
    {
        return Fail(errors, "a parameter has no \"name\"");
    }
    const Value* const value = JsonText::Find(object, "value");
    std::array<float, 4>& result = parameter.m_desc.m_defaultValue;
    std::size_t count = 1;
    bool isValid = value != nullptr;
    if (isValid && value->IsArray())
    {
        count = value->Size();
        isValid = count >= 2 && count <= 4 && ReadFloats(value, std::span(result.data(), count));
    }
    else
    {
        isValid = isValid && ReadFloat(*value, result[0]);
    }
    if (!isValid)
    {
        return Fail(errors, "the \"value\" of the parameter \"" + parameter.m_desc.m_name +
                                "\" must be a number, or an array of 2 to 4 numbers");
    }
    parameter.m_desc.m_type = static_cast<core::MaterialParameterType>(count);
    if (!ReadMetadata(object, kMetadata.size(), parameter.m_desc.m_metadata, errors))
    {
        return false;
    }
    source.m_parameters.push_back(std::move(parameter));
    return true;
}

bool ReadTexture(const Value& object, MaterialGraphSource& source, Errors& errors)
{
    MaterialGraphTexture texture;
    MaterialSourceTexture& sampled = texture.m_source;
    if (!JsonText::CheckMembers(object,
                                {"name", "usage", "path", "addressU", "addressV", "filter", "texCoord", "displayName",
                                 "tooltip", "category"},
                                "texture: ", errors))
    {
        return false;
    }
    if (!ReadText(JsonText::Find(object, "name"), sampled.m_name) || sampled.m_name.empty())
    {
        return Fail(errors, "a texture has no \"name\"");
    }
    const std::string what = "the texture \"" + sampled.m_name + "\" ";
    std::size_t index = 0;
    const Value* value = JsonText::Find(object, "usage");
    if (value == nullptr || !ReadEnum(*value, kUsages, index))
    {
        return Fail(errors, what + "needs a \"usage\": \"color\", \"data\" or \"normal\"");
    }
    texture.m_usage = static_cast<core::MaterialTextureUsage>(index);
    value = JsonText::Find(object, "path");
    if (value != nullptr && (!ReadText(value, sampled.m_path) || sampled.m_path.empty()))
    {
        return Fail(errors, what + "has an empty \"path\"");
    }
    for (const auto& [key, target] : {std::pair{"addressU", &sampled.m_addressU},
                                      std::pair{"addressV", &sampled.m_addressV}})
    {
        value = JsonText::Find(object, key);
        if (value != nullptr)
        {
            if (!ReadEnum(*value, kAddressModes, index))
            {
                return Fail(errors, what + "has an unknown address mode");
            }
            *target = static_cast<core::MaterialAddressMode>(index);
        }
    }
    value = JsonText::Find(object, "filter");
    if (value != nullptr)
    {
        if (!ReadEnum(*value, kFilters, index))
        {
            return Fail(errors, what + "has an unknown filter");
        }
        sampled.m_filter = static_cast<core::MaterialFilter>(index);
    }
    value = JsonText::Find(object, "texCoord");
    if (value != nullptr)
    {
        if (!value->IsUint() || value->GetUint() > 1)
        {
            return Fail(errors, what + "has a \"texCoord\" that is not 0 nor 1");
        }
        sampled.m_texCoordSet = static_cast<std::uint8_t>(value->GetUint());
    }
    if (!ReadMetadata(object, kTextureMetadataCount, texture.m_metadata, errors))
    {
        return false;
    }
    source.m_textures.push_back(std::move(texture));
    return true;
}

bool ReadValue(const Value& value, const core::GraphValue& expected, core::NodeValueData& data)
{
    data.m_type = core::GetGraphValueType(expected);
    const auto numbers = [&](std::size_t count) {
        std::array<float, 4> result{};
        if (!ReadFloats(&value, std::span(result.data(), count)))
        {
            return false;
        }
        for (rapidjson::SizeType i = 0; i < count; ++i)
        {
            // The text is the shortest one of a float, such as 0.1, which as a double is another number.
            data.m_numbers.push_back(result[i]);
        }
        return true;
    };
    switch (data.m_type)
    {
    case GraphValueType::Bool:
        if (!value.IsBool())
        {
            return false;
        }
        data.m_integer = value.GetBool() ? 1 : 0;
        return true;
    case GraphValueType::Int:
        if (!value.IsInt64())
        {
            return false;
        }
        data.m_integer = value.GetInt64();
        return true;
    case GraphValueType::Float:
    case GraphValueType::Double:
    {
        float checked = 0.0f;
        if (data.m_type == GraphValueType::Float ? !ReadFloat(value, checked) : !value.IsNumber())
        {
            return false;
        }
        data.m_numbers.push_back(data.m_type == GraphValueType::Float ? checked : value.GetDouble());
        return true;
    }
    case GraphValueType::Vec2: return numbers(2);
    case GraphValueType::Vec3: return numbers(3);
    case GraphValueType::Vec4: return numbers(4);
    case GraphValueType::String: return ReadText(&value, data.m_text);
    case GraphValueType::Object:
    {
        std::string text;
        return value.IsObject() && value.MemberCount() == 1 && ReadText(JsonText::Find(value, "object"), text) &&
               DecodeBase64(text, data.m_object);
    }
    default: return false; // No node has DVec3 nor Quat.
    }
}

// The "properties" or "inputs" of a node. Desc: NodePropertyDesc or PinDesc.
template <class Desc>
bool ReadValues(const Value& node, const char* key, const std::vector<Desc>& descriptions,
                std::vector<core::NodeValueData>& result, const std::string& where, Errors& errors)
{
    const Value* const object = JsonText::Find(node, key);
    if (object == nullptr)
    {
        return true;
    }
    if (!object->IsObject())
    {
        return Fail(errors, where + "\"" + key + "\" must be an object");
    }
    for (const auto& member : object->GetObject())
    {
        const std::string_view name = JsonText::View(member.name);
        const auto desc = std::find_if(descriptions.begin(), descriptions.end(),
                                       [name](const Desc& candidate) { return candidate.m_name == name; });
        core::NodeValueData data;
        data.m_name = name;
        const bool isRepeated =
            std::any_of(result.begin(), result.end(), [name](const auto& other) { return other.m_name == name; });
        if (desc == descriptions.end() || isRepeated)
        {
            return Fail(errors, where + (isRepeated ? "repeated \"" : "unknown \"") + data.m_name + "\"");
        }
        if (!ReadValue(member.value, desc->m_defaultValue, data))
        {
            return Fail(errors, where + "the value of \"" + data.m_name + "\" is not valid");
        }
        result.push_back(std::move(data));
    }
    return true;
}

bool ReadNode(const Value& object, const core::NodeGraphSchema& schema, core::NodeGraphData& graph, Errors& errors)
{
    core::NodeData node;
    if (!JsonText::CheckMembers(object, {"id", "type", "typeVersion", "position", "properties", "inputs"},
                                "node: ", errors))
    {
        return false;
    }
    if (!ReadId(JsonText::Find(object, "id"), node.m_id))
    {
        return Fail(errors, "a node has no \"id\"");
    }
    const std::string where = "node " + std::to_string(node.m_id) + ": ";
    const core::NodeType* const type =
        ReadText(JsonText::Find(object, "type"), node.m_type) ? schema.FindNodeType(node.m_type) : nullptr;
    if (type == nullptr)
    {
        return Fail(errors, where + "unknown type \"" + node.m_type + "\"");
    }
    node.m_typeVersion = 1;
    const Value* const version = JsonText::Find(object, "typeVersion");
    if (version != nullptr && !ReadId(version, node.m_typeVersion))
    {
        return Fail(errors, where + "\"typeVersion\" must be a whole number");
    }
    if (!ReadFloats(JsonText::Find(object, "position"), std::span(&node.m_position.x, 2)))
    {
        return Fail(errors, where + "\"position\" must be two numbers");
    }
    if (!ReadValues(object, "properties", type->m_properties, node.m_properties, where, errors) ||
        !ReadValues(object, "inputs", type->m_inputs, node.m_inputValues, where, errors))
    {
        return false;
    }
    graph.m_nodes.push_back(std::move(node));
    return true;
}

bool ReadGroup(const Value& object, core::GraphAnnotations& annotations, Errors& errors)
{
    core::GraphGroup group;
    const Value* const nodes = JsonText::Find(object, "nodes");
    if (!JsonText::CheckMembers(object, {"id", "name", "color", "nodes"}, "group: ", errors))
    {
        return false;
    }
    if (!ReadId(JsonText::Find(object, "id"), group.m_id) || !ReadText(JsonText::Find(object, "name"), group.m_name) ||
        !ReadFloats(JsonText::Find(object, "color"), std::span(&group.m_color.x, 3)) || nodes == nullptr ||
        !nodes->IsArray())
    {
        return Fail(errors, "a group is not valid");
    }
    for (const Value& node : nodes->GetArray())
    {
        std::uint32_t id = 0;
        if (!ReadId(&node, id))
        {
            return Fail(errors, "a group is not valid");
        }
        group.m_nodes.push_back(core::NodeId{id});
    }
    annotations.m_groups.push_back(std::move(group));
    return true;
}

bool ReadComment(const Value& object, core::GraphAnnotations& annotations, Errors& errors)
{
    core::GraphComment comment;
    if (!JsonText::CheckMembers(object, {"id", "text", "position", "size"}, "comment: ", errors))
    {
        return false;
    }
    if (!ReadId(JsonText::Find(object, "id"), comment.m_id) ||
        !ReadText(JsonText::Find(object, "text"), comment.m_text) ||
        !ReadFloats(JsonText::Find(object, "position"), std::span(&comment.m_position.x, 2)) ||
        !ReadFloats(JsonText::Find(object, "size"), std::span(&comment.m_size.x, 2)))
    {
        return Fail(errors, "a comment is not valid");
    }
    annotations.m_comments.push_back(std::move(comment));
    return true;
}

bool ReadHeader(const Value& document, MaterialGraphSource& source, Errors& errors)
{
    const Value* const version = JsonText::Find(document, "version");
    if (version == nullptr || !version->IsInt() || version->GetInt() != MaterialGraphFile::kVersion)
    {
        return Fail(errors, "\"version\" must be " + std::to_string(MaterialGraphFile::kVersion) +
                                ": a newer one needs a newer engine");
    }
    if (const Value* const blend = JsonText::Find(document, "blendMode"))
    {
        std::size_t index = 0;
        if (!ReadEnum(*blend, kBlendModes, index))
        {
            return Fail(errors, "\"blendMode\" must be \"opaque\", \"masked\" or \"blend\"");
        }
        source.m_blendMode = static_cast<core::MaterialBlendMode>(index);
    }
    if (const Value* const twoSided = JsonText::Find(document, "twoSided"))
    {
        if (!twoSided->IsBool())
        {
            return Fail(errors, "\"twoSided\" must be true or false");
        }
        source.m_twoSided = twoSided->GetBool();
    }
    if (const Value* const cutoff = JsonText::Find(document, "alphaCutoff"))
    {
        if (!ReadFloat(*cutoff, source.m_alphaCutoff) || source.m_alphaCutoff < 0.0f)
        {
            return Fail(errors, "\"alphaCutoff\" must be a number, not negative");
        }
    }
    return true;
}

bool ReadDocument(const Value& document, const core::NodeGraphSchema& schema, MaterialGraphSource& source,
                  Errors& errors)
{
    if (!JsonText::CheckMembers(document,
                                {"version", "blendMode", "twoSided", "alphaCutoff", "parameters", "textures",
                                 "nextNodeId", "nodes", "connections", "groups", "comments"},
                                "", errors) ||
        !ReadHeader(document, source, errors))
    {
        return false;
    }
    core::NodeGraphData graph;
    if (!ReadId(JsonText::Find(document, "nextNodeId"), graph.m_nextNodeId))
    {
        return Fail(errors, "\"nextNodeId\" is missing");
    }
    if (JsonText::Find(document, "nodes") == nullptr)
    {
        return Fail(errors, "\"nodes\" is missing");
    }
    const auto readConnection = [&](const Value& object) {
        core::ConnectionData connection;
        if (!JsonText::CheckMembers(object, {"from", "output", "to", "input"}, "connection: ", errors))
        {
            return false;
        }
        if (!ReadId(JsonText::Find(object, "from"), connection.m_fromNode) ||
            !ReadText(JsonText::Find(object, "output"), connection.m_output) ||
            !ReadId(JsonText::Find(object, "to"), connection.m_toNode) ||
            !ReadText(JsonText::Find(object, "input"), connection.m_input))
        {
            return Fail(errors, "a connection is not valid");
        }
        graph.m_connections.push_back(std::move(connection));
        return true;
    };
    if (!ReadList(document, "parameters", errors,
                  [&](const Value& object) { return ReadParameter(object, source, errors); }) ||
        !ReadList(document, "textures", errors,
                  [&](const Value& object) { return ReadTexture(object, source, errors); }) ||
        !ReadList(document, "nodes", errors,
                  [&](const Value& object) { return ReadNode(object, schema, graph, errors); }) ||
        !ReadList(document, "connections", errors, readConnection) ||
        !ReadList(document, "groups", errors,
                  [&](const Value& object) { return ReadGroup(object, source.m_content.m_annotations, errors); }) ||
        !ReadList(document, "comments", errors,
                  [&](const Value& object) { return ReadComment(object, source.m_content.m_annotations, errors); }))
    {
        return false;
    }
    const core::GraphLoadError error = core::NodeGraphSerializer::Load(std::move(graph), source.m_content.m_graph);
    if (error.m_result != core::GraphLoadResult::Success)
    {
        return Fail(errors, "node " + std::to_string(error.m_node.m_value) + ": " +
                                (error.m_result == core::GraphLoadResult::InvalidConnection
                                     ? std::string("a connection is not valid")
                                     : "the graph is not valid") +
                                (error.m_name.empty() ? "" : " (" + error.m_name + ")"));
    }
    if (!source.m_content.m_annotations.IsValid(source.m_content.m_graph))
    {
        return Fail(errors, "the groups or comments are not valid");
    }
    return true;
}

// An array of numbers in one line.
void Vector(Writer& writer, std::span<const float> values)
{
    writer.SetFormatOptions(rapidjson::kFormatSingleLineArray);
    writer.StartArray();
    for (const float value : values)
    {
        JsonText::Number(writer, value);
    }
    writer.EndArray();
    writer.SetFormatOptions(rapidjson::kFormatDefault);
}

void Name(Writer& writer, std::string_view key, std::string_view value)
{
    JsonText::Key(writer, key);
    JsonText::String(writer, value);
}

void Id(Writer& writer, std::string_view key, std::uint32_t value)
{
    JsonText::Key(writer, key);
    writer.Uint(value);
}

void WriteMetadata(Writer& writer, std::size_t count, const core::Metadata& metadata)
{
    for (std::size_t i = 0; i < count; ++i)
    {
        const auto found = metadata.find(kMetadata[i].m_key);
        if (found == metadata.end())
        {
            continue;
        }
        JsonText::Key(writer, kMetadata[i].m_json);
        if (const std::string* const text = std::get_if<std::string>(&found->second))
        {
            JsonText::String(writer, *text);
        }
        else if (const bool* const flag = std::get_if<bool>(&found->second))
        {
            writer.Bool(*flag);
        }
        else if (const std::int64_t* const integer = std::get_if<std::int64_t>(&found->second))
        {
            writer.Int64(*integer);
        }
        else
        {
            const std::string number = core::CodeNumber::Format(std::get<double>(found->second));
            writer.RawValue(number.data(), number.size(), rapidjson::kNumberType);
        }
    }
}

void WriteValue(Writer& writer, const core::GraphValue& value)
{
    if (const bool* const flag = std::get_if<bool>(&value))
    {
        writer.Bool(*flag);
    }
    else if (const std::int64_t* const integer = std::get_if<std::int64_t>(&value))
    {
        writer.Int64(*integer);
    }
    else if (const float* const number = std::get_if<float>(&value))
    {
        JsonText::Number(writer, *number);
    }
    else if (const double* const wide = std::get_if<double>(&value))
    {
        const std::string text = core::CodeNumber::Format(*wide);
        writer.RawValue(text.data(), text.size(), rapidjson::kNumberType);
    }
    else if (const glm::vec2* const two = std::get_if<glm::vec2>(&value))
    {
        Vector(writer, std::span(&two->x, 2));
    }
    else if (const glm::vec3* const three = std::get_if<glm::vec3>(&value))
    {
        Vector(writer, std::span(&three->x, 3));
    }
    else if (const glm::vec4* const four = std::get_if<glm::vec4>(&value))
    {
        Vector(writer, std::span(&four->x, 4));
    }
    else if (const std::string* const text = std::get_if<std::string>(&value))
    {
        JsonText::String(writer, *text);
    }
    else if (const core::GraphObject* const object = std::get_if<core::GraphObject>(&value))
    {
        writer.StartObject();
        Name(writer, "object", EncodeBase64(object->m_archive));
        writer.EndObject();
    }
    else
    {
        writer.Null();
    }
}

// Only those that are not as the type defines.
template <class Desc>
void WriteValues(Writer& writer, std::string_view key, const std::vector<Desc>& descriptions,
                 const std::vector<core::GraphValue>& values)
{
    bool isOpen = false;
    for (std::size_t i = 0; i < descriptions.size() && i < values.size(); ++i)
    {
        if (values[i] == descriptions[i].m_defaultValue)
        {
            continue;
        }
        if (!isOpen)
        {
            JsonText::Key(writer, key);
            writer.StartObject();
            isOpen = true;
        }
        JsonText::Key(writer, descriptions[i].m_name);
        WriteValue(writer, values[i]);
    }
    if (isOpen)
    {
        writer.EndObject();
    }
}

void WriteLists(Writer& writer, const MaterialGraphSource& source)
{
    if (!source.m_parameters.empty())
    {
        JsonText::Key(writer, "parameters");
        writer.StartArray();
        for (const MaterialGraphParameter& parameter : source.m_parameters)
        {
            writer.StartObject();
            Name(writer, "name", parameter.m_desc.m_name);
            JsonText::Key(writer, "value");
            const auto count = static_cast<std::size_t>(parameter.m_desc.m_type);
            if (count == 1)
            {
                JsonText::Number(writer, parameter.m_desc.m_defaultValue[0]);
            }
            else
            {
                Vector(writer, std::span(parameter.m_desc.m_defaultValue.data(), std::min<std::size_t>(count, 4)));
            }
            WriteMetadata(writer, kMetadata.size(), parameter.m_desc.m_metadata);
            writer.EndObject();
        }
        writer.EndArray();
    }
    if (source.m_textures.empty())
    {
        return;
    }
    JsonText::Key(writer, "textures");
    writer.StartArray();
    const MaterialSourceTexture defaults;
    for (const MaterialGraphTexture& texture : source.m_textures)
    {
        const MaterialSourceTexture& sampled = texture.m_source;
        writer.StartObject();
        Name(writer, "name", sampled.m_name);
        Name(writer, "usage", kUsages[static_cast<std::size_t>(texture.m_usage)]);
        if (!sampled.m_path.empty())
        {
            Name(writer, "path", sampled.m_path);
        }
        if (sampled.m_addressU != defaults.m_addressU)
        {
            Name(writer, "addressU", kAddressModes[static_cast<std::size_t>(sampled.m_addressU)]);
        }
        if (sampled.m_addressV != defaults.m_addressV)
        {
            Name(writer, "addressV", kAddressModes[static_cast<std::size_t>(sampled.m_addressV)]);
        }
        if (sampled.m_filter != defaults.m_filter)
        {
            Name(writer, "filter", kFilters[static_cast<std::size_t>(sampled.m_filter)]);
        }
        if (sampled.m_texCoordSet != defaults.m_texCoordSet)
        {
            Id(writer, "texCoord", sampled.m_texCoordSet);
        }
        WriteMetadata(writer, kTextureMetadataCount, texture.m_metadata);
        writer.EndObject();
    }
    writer.EndArray();
}

void WriteGraph(Writer& writer, const core::NodeGraph& graph)
{
    Id(writer, "nextNodeId", core::NodeGraphSerializer::Save(graph).m_nextNodeId);
    JsonText::Key(writer, "nodes");
    writer.StartArray();
    for (const core::GraphNode& node : graph.GetNodes())
    {
        writer.StartObject();
        Id(writer, "id", node.m_id.m_value);
        Name(writer, "type", node.m_type->m_name);
        if (node.m_type->m_version != 1)
        {
            Id(writer, "typeVersion", node.m_type->m_version);
        }
        JsonText::Key(writer, "position");
        Vector(writer, std::span(&node.m_position.x, 2));
        WriteValues(writer, "properties", node.m_type->m_properties, node.m_properties);
        WriteValues(writer, "inputs", node.m_type->m_inputs, node.m_inputValues);
        writer.EndObject();
    }
    writer.EndArray();
    if (graph.GetConnections().empty())
    {
        return;
    }
    JsonText::Key(writer, "connections");
    writer.StartArray();
    for (const core::GraphConnection& connection : graph.GetConnections())
    {
        writer.StartObject();
        Id(writer, "from", connection.m_fromNode.m_value);
        Name(writer, "output", graph.FindNode(connection.m_fromNode)->m_type->m_outputs[connection.m_output].m_name);
        Id(writer, "to", connection.m_toNode.m_value);
        Name(writer, "input", graph.FindNode(connection.m_toNode)->m_type->m_inputs[connection.m_input].m_name);
        writer.EndObject();
    }
    writer.EndArray();
}

void WriteAnnotations(Writer& writer, const core::GraphAnnotations& annotations)
{
    if (!annotations.m_groups.empty())
    {
        JsonText::Key(writer, "groups");
        writer.StartArray();
        for (const core::GraphGroup& group : annotations.m_groups)
        {
            writer.StartObject();
            Id(writer, "id", group.m_id);
            Name(writer, "name", group.m_name);
            JsonText::Key(writer, "color");
            Vector(writer, std::span(&group.m_color.x, 3));
            JsonText::Key(writer, "nodes");
            writer.SetFormatOptions(rapidjson::kFormatSingleLineArray);
            writer.StartArray();
            for (const core::NodeId node : group.m_nodes)
            {
                writer.Uint(node.m_value);
            }
            writer.EndArray();
            writer.SetFormatOptions(rapidjson::kFormatDefault);
            writer.EndObject();
        }
        writer.EndArray();
    }
    if (annotations.m_comments.empty())
    {
        return;
    }
    JsonText::Key(writer, "comments");
    writer.StartArray();
    for (const core::GraphComment& comment : annotations.m_comments)
    {
        writer.StartObject();
        Id(writer, "id", comment.m_id);
        Name(writer, "text", comment.m_text);
        JsonText::Key(writer, "position");
        Vector(writer, std::span(&comment.m_position.x, 2));
        JsonText::Key(writer, "size");
        Vector(writer, std::span(&comment.m_size.x, 2));
        writer.EndObject();
    }
    writer.EndArray();
}

} // namespace

std::optional<MaterialGraphSource> MaterialGraphFile::Read(std::string_view text, const MaterialNodeLibrary& library,
                                                           std::vector<std::string>& errors)
{
    rapidjson::Document document;
    if (!JsonText::Parse(text, document, errors))
    {
        return std::nullopt;
    }
    MaterialGraphSource source(library.GetSchema());
    if (!ReadDocument(document, library.GetSchema(), source, errors))
    {
        return std::nullopt;
    }
    return source;
}

std::string MaterialGraphFile::Write(const MaterialGraphSource& source)
{
    rapidjson::StringBuffer buffer;
    Writer writer(buffer);
    JsonText::Configure(writer);
    writer.StartObject();
    Id(writer, "version", kVersion);
    if (source.m_blendMode != core::MaterialBlendMode::Opaque)
    {
        Name(writer, "blendMode", kBlendModes[static_cast<std::size_t>(source.m_blendMode)]);
    }
    if (source.m_twoSided)
    {
        JsonText::Key(writer, "twoSided");
        writer.Bool(true);
    }
    if (source.m_alphaCutoff != 0.5f)
    {
        JsonText::Key(writer, "alphaCutoff");
        JsonText::Number(writer, source.m_alphaCutoff);
    }
    WriteLists(writer, source);
    WriteGraph(writer, source.m_content.m_graph);
    WriteAnnotations(writer, source.m_content.m_annotations);
    writer.EndObject();
    return JsonText::Take(buffer);
}

} // namespace reality::assetmeta
