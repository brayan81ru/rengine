#include <RealityAssetMeta/MaterialGraph/MaterialGraphEdits.h>

#include "MaterialGraphNames.h"

#include <RealityAssetMeta/MaterialGraph/MaterialGraphSource.h>
#include <RealityAssetMeta/MaterialGraph/MaterialNodeLibrary.h>
#include <RealityCore/Material/ShaderBaseDesc.h>
#include <RealityCore/NodeGraph/NodeGraphSchema.h>
#include <RealityCore/NodeGraph/NodeType.h>
#include <RealityCore/Reflection/PropertyMetadata.h>

#include <algorithm>
#include <cstdint>
#include <utility>
#include <vector>

namespace reality::assetmeta
{

namespace
{

constexpr std::string_view kDefaultBase = "Core_PBR";

bool HasParameter(const MaterialGraphSource& source, std::string_view name)
{
    return std::any_of(source.m_parameters.begin(), source.m_parameters.end(),
                       [name](const auto& parameter) { return parameter.m_desc.m_name == name; });
}

bool HasTexture(const MaterialGraphSource& source, std::string_view name)
{
    return std::any_of(source.m_textures.begin(), source.m_textures.end(),
                       [name](const auto& texture) { return texture.m_source.m_name == name; });
}

// The nodes that read the parameter, or the texture, of that name.
std::vector<core::NodeId> FindReaders(const core::NodeGraph& graph, std::string_view name, bool isParameter)
{
    std::vector<core::NodeId> readers;
    for (const core::GraphNode& node : graph.GetNodes())
    {
        const bool reads = isParameter ? MaterialNodeLibrary::IsParameter(*node.m_type)
                                       : MaterialNodeLibrary::IsTexture(*node.m_type);
        if (reads && std::get<std::string>(
                         node.m_properties[*node.m_type->FindProperty(MaterialNodeLibrary::kNameProperty)]) == name)
        {
            readers.push_back(node.m_id);
        }
    }
    return readers;
}

core::NodeId AddNode(core::NodeGraph& graph, std::string_view type, const glm::vec2& position)
{
    const core::NodeType* const found = graph.GetSchema().FindNodeType(type);
    return found != nullptr ? graph.AddNode(*found, position) : core::NodeId{};
}

void SetName(core::NodeGraph& graph, core::NodeId node, std::string_view name)
{
    const core::GraphNode* const found = graph.FindNode(node);
    if (found != nullptr)
    {
        graph.SetProperty(node, *found->m_type->FindProperty(MaterialNodeLibrary::kNameProperty), std::string(name));
    }
}

void Connect(core::NodeGraph& graph, core::NodeId from, std::string_view output, core::NodeId to,
             std::string_view input)
{
    const core::GraphNode* const source = graph.FindNode(from);
    const core::GraphNode* const target = graph.FindNode(to);
    if (source == nullptr || target == nullptr)
    {
        return;
    }
    const std::optional<std::uint32_t> outputIndex = source->m_type->FindOutput(output);
    const std::optional<std::uint32_t> inputIndex = target->m_type->FindInput(input);
    if (outputIndex && inputIndex)
    {
        graph.Connect({to, *inputIndex, from, *outputIndex});
    }
}

// The node that takes the place of another one stays in its group.
void ReplaceInGroups(core::GraphAnnotations& annotations, core::NodeId from, core::NodeId to)
{
    for (core::GraphGroup& group : annotations.m_groups)
    {
        if (std::erase(group.m_nodes, from) != 0)
        {
            group.m_nodes.insert(std::upper_bound(group.m_nodes.begin(), group.m_nodes.end(), to), to);
        }
    }
}

} // namespace

void MaterialGraphEdits::MakeDefault(MaterialGraphSource& source, std::string_view shaderBase)
{
    const core::NodeGraphSchema& schema = source.m_content.m_graph.GetSchema();
    source = MaterialGraphSource(schema);
    core::NodeGraph& graph = source.m_content.m_graph;

    MaterialGraphParameter color;
    color.m_desc.m_name = "BaseColor";
    color.m_desc.m_type = core::MaterialParameterType::Float4;
    color.m_desc.m_defaultValue = {0.8f, 0.8f, 0.8f, 1.0f};
    color.m_desc.m_metadata.emplace(core::PropertyMetadata::kDisplayName, std::string("Base Color"));
    color.m_desc.m_metadata.emplace(core::PropertyMetadata::kColor, true);
    source.m_parameters.push_back(std::move(color));

    const bool isKnown = schema.FindNodeType(MaterialNodeLibrary::GetOutputNode(shaderBase)) != nullptr;
    const core::NodeId output = AddNode(
        graph, MaterialNodeLibrary::GetOutputNode(isKnown ? shaderBase : kDefaultBase), glm::vec2(400.0f, 0.0f));
    const core::NodeId parameter = AddNode(graph, "Parameter.Float4", glm::vec2(0.0f));
    SetName(graph, parameter, "BaseColor");
    Connect(graph, parameter, "Value", output, "baseColor");
    Connect(graph, parameter, "A", output, core::ShaderBaseDesc::kOpacityField);
}

std::string MaterialGraphEdits::MakeUniqueName(const MaterialGraphSource& source, std::string_view wanted)
{
    std::string name;
    bool isWordStart = false;
    for (const char c : wanted)
    {
        const bool isLetter = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
        if (!isLetter && !(c >= '0' && c <= '9'))
        {
            isWordStart = !name.empty();
            continue;
        }
        name += isWordStart && c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c;
        isWordStart = false;
    }
    if (name.empty())
    {
        name = "Parameter";
    }
    else if (name.front() >= '0' && name.front() <= '9')
    {
        name.insert(name.begin(), '_');
    }
    std::string candidate = name;
    for (std::uint32_t number = 2;
         !MaterialGraphNames::IsValid(candidate) || HasParameter(source, candidate) || HasTexture(source, candidate);
         ++number)
    {
        candidate = name + std::to_string(number);
    }
    return candidate;
}

bool MaterialGraphEdits::Rename(MaterialGraphSource& source, std::string_view from, std::string_view to)
{
    const bool isParameter = HasParameter(source, from);
    if ((!isParameter && !HasTexture(source, from)) || !MaterialGraphNames::IsValid(to) ||
        (from != to && (HasParameter(source, to) || HasTexture(source, to))))
    {
        return false;
    }
    // Copies: from may be one of the names that change.
    const std::string oldName(from);
    const std::string newName(to);
    for (const core::NodeId node : FindReaders(source.m_content.m_graph, oldName, isParameter))
    {
        SetName(source.m_content.m_graph, node, newName);
    }
    for (MaterialGraphParameter& parameter : source.m_parameters)
    {
        if (parameter.m_desc.m_name == oldName)
        {
            parameter.m_desc.m_name = newName;
        }
    }
    for (MaterialGraphTexture& texture : source.m_textures)
    {
        if (texture.m_source.m_name == oldName)
        {
            texture.m_source.m_name = newName;
        }
    }
    return true;
}

bool MaterialGraphEdits::Move(MaterialGraphSource& source, std::string_view name, std::size_t index)
{
    const auto move = [index](auto& list, const auto& isWanted) {
        const auto found = std::find_if(list.begin(), list.end(), isWanted);
        if (found == list.end())
        {
            return false;
        }
        const auto target = list.begin() + static_cast<std::ptrdiff_t>(std::min(index, list.size() - 1));
        if (target == found)
        {
            return false;
        }
        if (target < found)
        {
            std::rotate(target, found, found + 1);
        }
        else
        {
            std::rotate(found, found + 1, target + 1);
        }
        return true;
    };
    return HasParameter(source, name)
        ? move(source.m_parameters, [name](const auto& entry) { return entry.m_desc.m_name == name; })
        : move(source.m_textures, [name](const auto& entry) { return entry.m_source.m_name == name; });
}

bool MaterialGraphEdits::Remove(MaterialGraphSource& source, std::string_view name)
{
    const bool isParameter = HasParameter(source, name);
    if (!isParameter && !HasTexture(source, name))
    {
        return false;
    }
    const std::string removed(name);
    for (const core::NodeId node : FindReaders(source.m_content.m_graph, removed, isParameter))
    {
        source.m_content.m_graph.RemoveNode(node);
    }
    source.m_content.m_annotations.Prune(source.m_content.m_graph);
    std::erase_if(source.m_parameters, [&](const auto& parameter) { return parameter.m_desc.m_name == removed; });
    std::erase_if(source.m_textures, [&](const auto& texture) { return texture.m_source.m_name == removed; });
    return true;
}

std::string MaterialGraphEdits::Promote(MaterialGraphSource& source, core::NodeId constant,
                                        std::string_view wantedName)
{
    core::NodeGraph& graph = source.m_content.m_graph;
    const core::GraphNode* const node = graph.FindNode(constant);
    if (node == nullptr || !node->m_type->m_name.starts_with("Constant."))
    {
        return {};
    }

    MaterialGraphParameter parameter;
    const core::GraphValue& value = node->m_properties.front();
    std::array<float, 4>& result = parameter.m_desc.m_defaultValue;
    int count = 1;
    if (const float* const number = std::get_if<float>(&value))
    {
        result = {*number};
    }
    else if (const glm::vec2* const two = std::get_if<glm::vec2>(&value))
    {
        result = {two->x, two->y};
        count = 2;
    }
    else if (const glm::vec3* const three = std::get_if<glm::vec3>(&value))
    {
        result = {three->x, three->y, three->z};
        count = 3;
    }
    else if (const glm::vec4* const four = std::get_if<glm::vec4>(&value))
    {
        result = {four->x, four->y, four->z, four->w};
        count = 4;
    }
    parameter.m_desc.m_type = static_cast<core::MaterialParameterType>(count);
    if (node->m_type->m_name == "Constant.Color")
    {
        parameter.m_desc.m_metadata.emplace(core::PropertyMetadata::kColor, true);
    }
    parameter.m_desc.m_name = MakeUniqueName(source, wantedName);

    // Adding a node moves the others: nothing of the constant is kept by reference.
    const glm::vec2 position = node->m_position;
    std::vector<core::GraphConnection> outgoing;
    for (std::uint32_t output = 0; output < node->m_type->m_outputs.size(); ++output)
    {
        const std::vector<core::GraphConnection> found = graph.GetOutgoing(constant, output);
        outgoing.insert(outgoing.end(), found.begin(), found.end());
    }
    const std::string_view typeName = count == 1 ? MaterialNodeLibrary::kFloat
                                      : count == 2 ? MaterialNodeLibrary::kFloat2
                                      : count == 3 ? MaterialNodeLibrary::kFloat3
                                                   : MaterialNodeLibrary::kFloat4;
    const core::NodeId added = AddNode(graph, "Parameter." + std::string(typeName), position);
    if (!added)
    {
        return {};
    }
    SetName(graph, added, parameter.m_desc.m_name);
    graph.RemoveNode(constant);
    for (core::GraphConnection connection : outgoing)
    {
        connection.m_fromNode = added; // Both nodes have the same outputs.
        graph.Connect(connection);
    }
    ReplaceInGroups(source.m_content.m_annotations, constant, added);
    source.m_parameters.push_back(std::move(parameter));
    return source.m_parameters.back().m_desc.m_name;
}

std::string MaterialGraphEdits::AddTexture(MaterialGraphSource& source, std::string_view path,
                                           core::MaterialTextureUsage usage, const glm::vec2& position)
{
    core::NodeGraph& graph = source.m_content.m_graph;
    std::string_view stem = path.substr(path.find_last_of('/') + 1);
    stem = stem.substr(0, stem.find_last_of('.'));

    const bool isNormal = usage == core::MaterialTextureUsage::Normal;
    const std::string_view reader = isNormal                                    ? "Texture.Normal"
                                    : usage == core::MaterialTextureUsage::Data ? "Texture.Data"
                                                                                : "Texture.Color";
    const core::NodeId texture = AddNode(graph, reader, position);
    const core::NodeId sample = AddNode(graph, isNormal ? "Texture.SampleNormal" : "Texture.Sample",
                                        position + glm::vec2(260.0f, 0.0f));
    if (!texture || !sample)
    {
        graph.RemoveNode(texture);
        return {};
    }

    MaterialGraphTexture added;
    added.m_source.m_name = MakeUniqueName(source, stem.empty() ? std::string_view("Texture") : stem);
    added.m_source.m_path = path;
    added.m_usage = usage;
    SetName(graph, texture, added.m_source.m_name);
    Connect(graph, texture, "Texture", sample, "Texture");
    source.m_textures.push_back(std::move(added));
    return source.m_textures.back().m_source.m_name;
}

bool MaterialGraphEdits::SetShaderBase(MaterialGraphSource& source, std::string_view shaderBase)
{
    core::NodeGraph& graph = source.m_content.m_graph;
    const std::string typeName = MaterialNodeLibrary::GetOutputNode(shaderBase);
    const core::NodeType* const type = graph.GetSchema().FindNodeType(typeName);
    if (type == nullptr)
    {
        return false;
    }
    core::NodeId old{};
    for (const core::GraphNode& node : graph.GetNodes())
    {
        if (MaterialNodeLibrary::GetShaderBase(*node.m_type))
        {
            old = node.m_id;
            break;
        }
    }
    if (!old)
    {
        return static_cast<bool>(graph.AddNode(*type, glm::vec2(400.0f, 0.0f)));
    }
    if (graph.FindNode(old)->m_type == type)
    {
        return true;
    }

    const glm::vec2 position = graph.FindNode(old)->m_position;
    const core::NodeId added = graph.AddNode(*type, position);
    if (!added)
    {
        return false;
    }
    const core::GraphNode& previous = *graph.FindNode(old);
    std::vector<core::GraphConnection> connections;
    std::vector<std::pair<std::uint32_t, core::GraphValue>> values;
    for (std::uint32_t input = 0; input < previous.m_type->m_inputs.size(); ++input)
    {
        const std::optional<std::uint32_t> target = type->FindInput(previous.m_type->m_inputs[input].m_name);
        if (!target)
        {
            continue;
        }
        if (previous.m_inputValues[input] != previous.m_type->m_inputs[input].m_defaultValue)
        {
            values.emplace_back(*target, previous.m_inputValues[input]);
        }
        for (const core::GraphConnection& connection : graph.GetIncoming(old, input))
        {
            connections.push_back({added, *target, connection.m_fromNode, connection.m_output});
        }
    }
    graph.RemoveNode(old);
    for (const core::GraphConnection& connection : connections)
    {
        graph.Connect(connection);
    }
    for (auto& [input, value] : values)
    {
        graph.SetInputValue(added, input, std::move(value));
    }
    ReplaceInGroups(source.m_content.m_annotations, old, added);
    return true;
}

} // namespace reality::assetmeta
