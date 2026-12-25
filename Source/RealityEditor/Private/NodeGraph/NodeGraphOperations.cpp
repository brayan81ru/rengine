#include <RealityEditor/NodeGraph/NodeGraphOperations.h>

#include <RealityCore/NodeGraph/AnnotatedGraph.h>
#include <RealityCore/NodeGraph/NodeGraphSchema.h>
#include <RealityCore/NodeGraph/NodeMetadata.h>
#include <RealityCore/NodeGraph/NodeType.h>
#include <RealityCore/NodeGraph/PinType.h>
#include <RealityEditor/NodeGraph/GraphAutoLayout.h>
#include <RealityEditor/NodeGraph/INodeGraphDocument.h>

#include <algorithm>
#include <limits>
#include <map>
#include <utility>
#include <variant>

namespace reality::editor
{
namespace
{

using core::GraphEditResult;

std::string MetadataText(const core::Metadata& metadata, std::string_view key)
{
    const auto found = metadata.find(key);
    const std::string* const text = found == metadata.end() ? nullptr : std::get_if<std::string>(&found->second);
    return text != nullptr ? *text : std::string();
}

const core::PinDesc* FindPin(const core::NodeGraph& graph, const GraphPinRef& pin) noexcept
{
    const core::GraphNode* const node = graph.FindNode(pin.m_node);
    if (node == nullptr)
    {
        return nullptr;
    }
    const auto& pins = pin.m_isOutput ? node->m_type->m_outputs : node->m_type->m_inputs;
    return pin.m_pin < pins.size() ? &pins[pin.m_pin] : nullptr;
}

// From the output to the input, whatever the order of the two.
std::optional<core::GraphConnection> MakeConnection(const GraphPinRef& a, const GraphPinRef& b) noexcept
{
    if (a.m_isOutput == b.m_isOutput)
    {
        return std::nullopt;
    }
    const GraphPinRef& from = a.m_isOutput ? a : b;
    const GraphPinRef& to = a.m_isOutput ? b : a;
    return core::GraphConnection{to.m_node, to.m_pin, from.m_node, from.m_pin};
}

// Takes out what there is in an input that only takes one connection.
void FreeInput(core::NodeGraph& graph, core::NodeId node, std::uint32_t input)
{
    const core::GraphNode* const found = graph.FindNode(node);
    if (found == nullptr || found->m_type->m_inputs[input].m_capacity != core::PinCapacity::Single)
    {
        return;
    }
    const auto incoming = graph.GetIncoming(node, input);
    if (!incoming.empty())
    {
        const core::GraphConnection connection = incoming.front();
        graph.Disconnect(connection);
    }
}

// Puts a node of another type in the place of one, with what of it still fits, by name.
core::NodeId ReplaceNode(core::AnnotatedGraph& content, core::NodeId old, const core::NodeType& type)
{
    core::NodeGraph& graph = content.m_graph;
    const core::GraphNode* const before = graph.FindNode(old);
    if (before == nullptr)
    {
        return {};
    }
    // Adding a node moves the others: everything is taken out first.
    const core::NodeType& oldType = *before->m_type;
    const std::vector<core::GraphValue> properties = before->m_properties;
    const std::vector<core::GraphValue> values = before->m_inputValues;
    std::vector<core::GraphConnection> connections;
    for (const core::GraphConnection& connection : graph.GetConnections())
    {
        if (connection.m_fromNode == old || connection.m_toNode == old)
        {
            connections.push_back(connection);
        }
    }
    const core::NodeId added = graph.AddNode(type, before->m_position);
    if (!added)
    {
        return {};
    }
    for (std::uint32_t i = 0; i < properties.size(); ++i)
    {
        if (const auto target = type.FindProperty(oldType.m_properties[i].m_name))
        {
            static_cast<void>(graph.SetProperty(added, *target, properties[i])); // Of another type: refused.
        }
    }
    for (std::uint32_t i = 0; i < values.size(); ++i)
    {
        const auto target = type.FindInput(oldType.m_inputs[i].m_name);
        if (target && values[i] != oldType.m_inputs[i].m_defaultValue)
        {
            static_cast<void>(graph.SetInputValue(added, *target, values[i]));
        }
    }
    graph.RemoveNode(old);
    for (core::GraphConnection connection : connections)
    {
        if (connection.m_toNode == old)
        {
            const auto target = type.FindInput(oldType.m_inputs[connection.m_input].m_name);
            if (!target)
            {
                continue;
            }
            connection.m_toNode = added;
            connection.m_input = *target;
        }
        if (connection.m_fromNode == old)
        {
            const auto source = type.FindOutput(oldType.m_outputs[connection.m_output].m_name);
            if (!source)
            {
                continue;
            }
            connection.m_fromNode = added;
            connection.m_output = *source;
        }
        static_cast<void>(graph.Connect(connection));
    }
    for (core::GraphGroup& group : content.m_annotations.m_groups)
    {
        if (std::erase(group.m_nodes, old) != 0)
        {
            group.m_nodes.insert(std::ranges::upper_bound(group.m_nodes, added), added);
        }
    }
    return added;
}

// See NodeGraphOperations::Connect.
void AdaptVariant(core::AnnotatedGraph& content, const core::GraphConnection& made)
{
    const core::NodeGraph& graph = content.m_graph;
    const core::GraphNode* const target = graph.FindNode(made.m_toNode);
    const core::GraphNode* const source = graph.FindNode(made.m_fromNode);
    if (target == nullptr || source == nullptr)
    {
        return;
    }
    const std::string family = MetadataText(target->m_type->m_metadata, core::NodeMetadata::kFamily);
    const std::string& input = target->m_type->m_inputs[made.m_input].m_name;
    const core::PinTypeId wanted = source->m_type->m_outputs[made.m_output].m_type;
    if (family.empty() || target->m_type->m_inputs[made.m_input].m_type == wanted)
    {
        return;
    }
    for (const core::GraphConnection& connection : graph.GetConnections())
    {
        if (connection != made && (connection.m_toNode == made.m_toNode || connection.m_fromNode == made.m_toNode))
        {
            return;
        }
    }
    for (const core::NodeType* const type : graph.GetSchema().GetNodeTypes())
    {
        if (MetadataText(type->m_metadata, core::NodeMetadata::kFamily) != family)
        {
            continue;
        }
        const auto pin = type->FindInput(input);
        if (pin && type->m_inputs[*pin].m_type == wanted)
        {
            static_cast<void>(ReplaceNode(content, made.m_toNode, *type));
            return;
        }
    }
}

} // namespace

core::NodeId NodeGraphOperations::AddNode(INodeGraphDocument& document, const core::NodeType& type,
                                          const glm::vec2& position, const std::optional<GraphPinRef>& wire)
{
    if (document.IsUnique(type)
        && std::ranges::any_of(document.GetContent().m_graph.GetNodes(),
                               [&type](const core::GraphNode& node) { return node.m_type == &type; }))
    {
        return {};
    }
    core::AnnotatedGraph& content = document.BeginEdit("Add Node");
    core::NodeGraph& graph = content.m_graph;
    const core::NodeId added = graph.AddNode(type, position);
    if (!added)
    {
        document.CancelEdit();
        return {};
    }
    const core::PinDesc* const end = wire ? FindPin(graph, *wire) : nullptr;
    if (end != nullptr)
    {
        const bool toInput = wire->m_isOutput;
        const auto& pins = toInput ? type.m_inputs : type.m_outputs;
        // The pin of the same type first, then one that converts.
        std::optional<GraphPinRef> chosen;
        for (const bool mustBeEqual : {true, false})
        {
            for (std::uint32_t i = 0; !chosen && i < pins.size(); ++i)
            {
                const bool fits = mustBeEqual ? pins[i].m_type == end->m_type
                    : toInput                 ? graph.GetSchema().IsCompatible(end->m_type, pins[i].m_type)
                                              : graph.GetSchema().IsCompatible(pins[i].m_type, end->m_type);
                if (fits)
                {
                    chosen = GraphPinRef{added, i, !toInput};
                }
            }
        }
        if (chosen)
        {
            const core::GraphConnection connection = *MakeConnection(*wire, *chosen);
            FreeInput(graph, connection.m_toNode, connection.m_input);
            static_cast<void>(graph.Connect(connection));
        }
    }
    document.CommitEdit();
    return added;
}

std::size_t NodeGraphOperations::RemoveNodes(INodeGraphDocument& document, std::span<const core::NodeId> nodes)
{
    std::vector<core::NodeId> removable;
    for (const core::NodeId node : nodes)
    {
        const core::GraphNode* const found = document.GetContent().m_graph.FindNode(node);
        if (found != nullptr && !document.IsUnique(*found->m_type))
        {
            removable.push_back(node);
        }
    }
    if (removable.empty())
    {
        return 0;
    }
    core::AnnotatedGraph& content = document.BeginEdit(removable.size() == 1 ? "Delete Node" : "Delete Nodes");
    for (const core::NodeId node : removable)
    {
        content.m_graph.RemoveNode(node);
    }
    content.m_annotations.Prune(content.m_graph);
    document.CommitEdit();
    return removable.size();
}

core::GraphEditResult NodeGraphOperations::CanConnect(const INodeGraphDocument& document, const GraphPinRef& a,
                                                      const GraphPinRef& b)
{
    const core::NodeGraph& graph = document.GetContent().m_graph;
    const auto connection = MakeConnection(a, b);
    if (FindPin(graph, a) == nullptr || FindPin(graph, b) == nullptr)
    {
        return GraphEditResult::UnknownPin;
    }
    if (!connection)
    {
        return GraphEditResult::IncompatibleTypes;
    }
    const GraphEditResult result = graph.CanConnect(*connection);
    if (result != GraphEditResult::PinOccupied)
    {
        return result;
    }
    core::NodeGraph freed = graph;
    FreeInput(freed, connection->m_toNode, connection->m_input);
    return freed.CanConnect(*connection);
}

std::string NodeGraphOperations::ExplainConnect(const INodeGraphDocument& document, const GraphPinRef& a,
                                                const GraphPinRef& b)
{
    switch (CanConnect(document, a, b))
    {
    case GraphEditResult::Success: return {};
    case GraphEditResult::AlreadyConnected: return "They are already connected";
    case GraphEditResult::WouldCreateCycle: return "The connection would create a cycle";
    case GraphEditResult::IncompatibleTypes:
    {
        if (a.m_isOutput == b.m_isOutput)
        {
            return "Connect an output to an input";
        }
        const core::NodeGraph& graph = document.GetContent().m_graph;
        const core::PinDesc* const from = FindPin(graph, a.m_isOutput ? a : b);
        const core::PinDesc* const to = FindPin(graph, a.m_isOutput ? b : a);
        const core::PinType* const fromType = graph.GetSchema().FindPinType(from->m_type);
        const core::PinType* const toType = graph.GetSchema().FindPinType(to->m_type);
        return (fromType != nullptr ? fromType->m_name : std::string("?")) + " does not convert to "
            + (toType != nullptr ? toType->m_name : std::string("?"));
    }
    default: return "These pins cannot be connected";
    }
}

core::GraphEditResult NodeGraphOperations::Connect(INodeGraphDocument& document, const GraphPinRef& a,
                                                   const GraphPinRef& b,
                                                   const std::optional<core::GraphConnection>& replaced)
{
    const GraphEditResult possible = CanConnect(document, a, b);
    if (possible != GraphEditResult::Success)
    {
        return possible;
    }
    const core::GraphConnection connection = *MakeConnection(a, b);
    core::AnnotatedGraph& content = document.BeginEdit("Connect");
    if (replaced)
    {
        static_cast<void>(content.m_graph.Disconnect(*replaced));
    }
    FreeInput(content.m_graph, connection.m_toNode, connection.m_input);
    const GraphEditResult result = content.m_graph.Connect(connection);
    if (result != GraphEditResult::Success)
    {
        document.CancelEdit();
        return result;
    }
    AdaptVariant(content, connection);
    document.CommitEdit();
    return result;
}

bool NodeGraphOperations::Disconnect(INodeGraphDocument& document, const GraphPinRef& pin)
{
    std::vector<core::GraphConnection> found;
    for (const core::GraphConnection& connection : document.GetContent().m_graph.GetConnections())
    {
        const bool isOfPin = pin.m_isOutput
            ? connection.m_fromNode == pin.m_node && connection.m_output == pin.m_pin
            : connection.m_toNode == pin.m_node && connection.m_input == pin.m_pin;
        if (isOfPin)
        {
            found.push_back(connection);
        }
    }
    if (found.empty())
    {
        return false;
    }
    core::AnnotatedGraph& content = document.BeginEdit("Disconnect");
    for (const core::GraphConnection& connection : found)
    {
        static_cast<void>(content.m_graph.Disconnect(connection));
    }
    document.CommitEdit();
    return true;
}

std::size_t NodeGraphOperations::DisconnectNodes(INodeGraphDocument& document, std::span<const core::NodeId> nodes)
{
    std::vector<core::GraphConnection> found;
    for (const core::GraphConnection& connection : document.GetContent().m_graph.GetConnections())
    {
        if (std::ranges::find(nodes, connection.m_fromNode) != nodes.end()
            || std::ranges::find(nodes, connection.m_toNode) != nodes.end())
        {
            found.push_back(connection);
        }
    }
    if (found.empty())
    {
        return 0;
    }
    core::AnnotatedGraph& content = document.BeginEdit("Disconnect");
    for (const core::GraphConnection& connection : found)
    {
        static_cast<void>(content.m_graph.Disconnect(connection));
    }
    document.CommitEdit();
    return found.size();
}

core::NodeId NodeGraphOperations::ChangeVariant(INodeGraphDocument& document, core::NodeId node,
                                                const core::NodeType& type)
{
    const core::GraphNode* const found = document.GetContent().m_graph.FindNode(node);
    if (found == nullptr || found->m_type == &type
        || MetadataText(found->m_type->m_metadata, core::NodeMetadata::kFamily)
            != MetadataText(type.m_metadata, core::NodeMetadata::kFamily))
    {
        return node;
    }
    core::AnnotatedGraph& content = document.BeginEdit("Change Variant");
    const core::NodeId added = ReplaceNode(content, node, type);
    if (!added)
    {
        document.CancelEdit();
        return node;
    }
    document.CommitEdit();
    return added;
}

GraphFragment NodeGraphOperations::Copy(const INodeGraphDocument& document, std::span<const core::NodeId> nodes)
{
    const core::NodeGraph& graph = document.GetContent().m_graph;
    GraphFragment fragment;
    fragment.m_schema = &graph.GetSchema();
    fragment.m_origin = glm::vec2(std::numeric_limits<float>::max());
    for (const core::GraphNode& node : graph.GetNodes())
    {
        if (!document.IsUnique(*node.m_type) && std::ranges::find(nodes, node.m_id) != nodes.end())
        {
            fragment.m_nodes.push_back(node);
            fragment.m_origin = glm::min(fragment.m_origin, node.m_position);
        }
    }
    for (const core::GraphConnection& connection : graph.GetConnections())
    {
        const auto isCopied = [&fragment](core::NodeId id) {
            return std::ranges::any_of(fragment.m_nodes, [id](const core::GraphNode& n) { return n.m_id == id; });
        };
        if (isCopied(connection.m_fromNode) && isCopied(connection.m_toNode))
        {
            fragment.m_connections.push_back(connection);
        }
    }
    if (fragment.m_nodes.empty())
    {
        fragment.m_origin = glm::vec2(0.0f);
    }
    fragment.m_data = document.CopyData(fragment.m_nodes);
    return fragment;
}

std::vector<core::NodeId> NodeGraphOperations::Paste(INodeGraphDocument& document, const GraphFragment& fragment,
                                                     const glm::vec2& position)
{
    std::vector<core::NodeId> added;
    if (fragment.IsEmpty() || fragment.m_schema != &document.GetContent().m_graph.GetSchema())
    {
        return added;
    }
    core::NodeGraph& graph = document.BeginEdit("Paste").m_graph;
    document.PasteData(fragment.m_data);
    std::map<std::uint32_t, core::NodeId> ids;
    for (const core::GraphNode& node : fragment.m_nodes)
    {
        const core::NodeId id = graph.AddNode(*node.m_type, position + (node.m_position - fragment.m_origin));
        if (!id)
        {
            continue;
        }
        for (std::uint32_t i = 0; i < node.m_properties.size(); ++i)
        {
            static_cast<void>(graph.SetProperty(id, i, node.m_properties[i]));
        }
        for (std::uint32_t i = 0; i < node.m_inputValues.size(); ++i)
        {
            if (node.m_inputValues[i] != node.m_type->m_inputs[i].m_defaultValue)
            {
                static_cast<void>(graph.SetInputValue(id, i, node.m_inputValues[i]));
            }
        }
        ids.emplace(node.m_id.m_value, id);
        added.push_back(id);
    }
    for (core::GraphConnection connection : fragment.m_connections)
    {
        const auto from = ids.find(connection.m_fromNode.m_value);
        const auto to = ids.find(connection.m_toNode.m_value);
        if (from != ids.end() && to != ids.end())
        {
            connection.m_fromNode = from->second;
            connection.m_toNode = to->second;
            static_cast<void>(graph.Connect(connection));
        }
    }
    document.CommitEdit();
    return added;
}

std::uint32_t NodeGraphOperations::Group(INodeGraphDocument& document, std::string name,
                                         std::span<const core::NodeId> nodes)
{
    if (nodes.empty())
    {
        return 0;
    }
    const std::uint32_t id = document.BeginEdit("Group").m_annotations.AddGroup(std::move(name), nodes);
    document.CommitEdit();
    return id;
}

bool NodeGraphOperations::Ungroup(INodeGraphDocument& document, std::uint32_t group)
{
    const auto& groups = document.GetContent().m_annotations.m_groups;
    if (std::ranges::find(groups, group, &core::GraphGroup::m_id) == groups.end())
    {
        return false;
    }
    std::erase_if(document.BeginEdit("Ungroup").m_annotations.m_groups,
                  [group](const core::GraphGroup& g) { return g.m_id == group; });
    document.CommitEdit();
    return true;
}

std::uint32_t NodeGraphOperations::AddComment(INodeGraphDocument& document, const glm::vec2& position)
{
    auto& comments = document.BeginEdit("Add Comment").m_annotations.m_comments;
    core::GraphComment comment;
    comment.m_id = comments.empty() ? 1 : comments.back().m_id + 1;
    comment.m_text = "Comment";
    comment.m_position = position;
    comments.push_back(comment);
    document.CommitEdit();
    return comment.m_id;
}

bool NodeGraphOperations::SetGroupName(INodeGraphDocument& document, std::uint32_t group, std::string name)
{
    const auto& groups = document.GetContent().m_annotations.m_groups;
    const auto found = std::ranges::find(groups, group, &core::GraphGroup::m_id);
    if (found == groups.end() || found->m_name == name)
    {
        return false;
    }
    for (core::GraphGroup& g : document.BeginEdit("Rename Group").m_annotations.m_groups)
    {
        if (g.m_id == group)
        {
            g.m_name = std::move(name);
        }
    }
    document.CommitEdit();
    return true;
}

bool NodeGraphOperations::SetCommentText(INodeGraphDocument& document, std::uint32_t comment, std::string text)
{
    const auto& comments = document.GetContent().m_annotations.m_comments;
    const auto found = std::ranges::find(comments, comment, &core::GraphComment::m_id);
    if (found == comments.end() || found->m_text == text)
    {
        return false;
    }
    // The box grows with its text, from the size that a new one has.
    std::size_t lines = 1;
    std::size_t longest = 0;
    std::size_t length = 0;
    for (const char c : text)
    {
        lines += c == '\n' ? 1 : 0;
        length = c == '\n' ? 0 : length + 1;
        longest = std::max(longest, length);
    }
    const core::GraphComment standard;
    const glm::vec2 size = glm::max(
        standard.m_size, glm::vec2(8.0f * static_cast<float>(longest) + 16.0f, 18.0f * static_cast<float>(lines) + 16.0f));
    for (core::GraphComment& c : document.BeginEdit("Edit Comment").m_annotations.m_comments)
    {
        if (c.m_id == comment)
        {
            c.m_text = std::move(text);
            c.m_size = size;
        }
    }
    document.CommitEdit();
    return true;
}

bool NodeGraphOperations::Arrange(INodeGraphDocument& document)
{
    const auto positions = [](const core::AnnotatedGraph& content) {
        std::vector<glm::vec2> result;
        for (const core::GraphNode& node : content.m_graph.GetNodes())
        {
            result.push_back(node.m_position);
        }
        return result;
    };
    const std::vector<glm::vec2> before = positions(document.GetContent());
    core::AnnotatedGraph& content = document.BeginEdit("Auto Layout");
    GraphAutoLayout::Apply(content, {});
    if (positions(content) == before)
    {
        document.CancelEdit();
        return false;
    }
    document.CommitEdit();
    return true;
}

bool NodeGraphOperations::RemoveComment(INodeGraphDocument& document, std::uint32_t comment)
{
    const auto& comments = document.GetContent().m_annotations.m_comments;
    if (std::ranges::find(comments, comment, &core::GraphComment::m_id) == comments.end())
    {
        return false;
    }
    std::erase_if(document.BeginEdit("Delete Comment").m_annotations.m_comments,
                  [comment](const core::GraphComment& c) { return c.m_id == comment; });
    document.CommitEdit();
    return true;
}

} // namespace reality::editor
