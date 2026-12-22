#include <RealityCore/NodeGraph/GraphCodeSession.h>

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/NodeGraph/GraphTopology.h>
#include <RealityCore/NodeGraph/ICodeLanguage.h>
#include <RealityCore/NodeGraph/NodeEmitContext.h>
#include <RealityCore/NodeGraph/NodeGraph.h>
#include <RealityCore/NodeGraph/NodeGraphSchema.h>

#include "GraphCodeSessionImpl.h"

#include <span>

namespace reality::core
{
namespace
{

constexpr std::string_view kIndent = "    ";

std::string PinText(const NodeType& type, const PinDesc& pin)
{
    return type.m_name + "." + pin.m_name;
}

} // namespace

bool GraphCodeSession::Impl::Fail(GraphCompileResult result, NodeId node, std::string message)
{
    if (CanContinue())
    {
        m_error = GraphCompileError{result, node, std::move(message)};
    }
    return false;
}

bool GraphCodeSession::Impl::IsEmitted(NodeId node) const noexcept
{
    const auto found = m_nodes.find(node.m_value);
    return found != m_nodes.end() && IsVisible(found->second.m_isFlowNode, found->second.m_epoch);
}

void GraphCodeSession::Impl::SetNode(std::uint32_t node, EmittedNode value)
{
    const auto found = m_nodes.find(node);
    if (!m_scopes.empty())
    {
        Change change;
        change.m_key = node;
        change.m_isNode = true;
        if (found != m_nodes.end())
        {
            change.m_node = found->second;
        }
        m_changes.push_back(std::move(change));
    }
    m_nodes.insert_or_assign(node, value);
}

void GraphCodeSession::Impl::SetVariable(std::uint64_t key, std::optional<Variable> value)
{
    const auto found = m_variables.find(key);
    if (found == m_variables.end() && !value)
    {
        return;
    }
    if (!m_scopes.empty())
    {
        Change change;
        change.m_key = key;
        if (found != m_variables.end())
        {
            change.m_variable = found->second;
        }
        m_changes.push_back(std::move(change));
    }
    if (value)
    {
        m_variables.insert_or_assign(key, std::move(*value));
    }
    else
    {
        m_variables.erase(found);
    }
}

bool GraphCodeSession::Impl::AddBodyLine(std::string_view line)
{
    if (line.find_first_of("\r\n") != std::string_view::npos)
    {
        return Fail(GraphCompileResult::NodeFailed, m_currentNode, "A line of code has a line break");
    }
    std::string text;
    if (!line.empty())
    {
        for (std::size_t level = 0; level < m_scopes.size(); ++level)
        {
            text += kIndent;
        }
        text += line;
    }
    m_code.m_body.push_back(GeneratedLine{std::move(text), m_currentNode});
    return true;
}

void GraphCodeSession::Impl::AddPrelude(std::string_view key, std::string_view text)
{
    if (const auto found = m_preludeTexts.find(key); found != m_preludeTexts.end())
    {
        if (found->second != text)
        {
            Fail(GraphCompileResult::PreludeConflict, m_currentNode,
                 "Two different preludes with the key " + std::string(key));
        }
        return;
    }
    m_preludeTexts.emplace(key, text);

    while (!text.empty())
    {
        const std::size_t end = text.find('\n');
        std::string_view line = text.substr(0, end);
        if (!line.empty() && line.back() == '\r')
        {
            line.remove_suffix(1);
        }
        m_code.m_prelude.push_back(GeneratedLine{std::string(line), m_currentNode});
        text.remove_prefix(end == std::string_view::npos ? text.size() : end + 1);
    }
}

bool GraphCodeSession::Impl::Emit(const GraphNode& node)
{
    const NodeType& type = *node.m_type;
    const INodeEmitter* const emitter = m_emitters->Find(type);
    if (emitter == nullptr)
    {
        return Fail(GraphCompileResult::MissingImplementation, node.m_id, "No emitter for " + type.m_name);
    }

    // Recorded before emitting: the nodes of a loop body use the outputs of the loop.
    SetNode(node.m_id.m_value, EmittedNode{m_epoch, type.m_isFlowNode});
    for (std::uint32_t output = 0; output < type.m_outputs.size(); ++output)
    {
        SetVariable(MakeKey(node.m_id, output), std::nullopt);
    }

    const NodeId previous = m_currentNode;
    m_currentNode = node.m_id;
    NodeEmitContext context(*m_session, node);
    const bool isEmitted = emitter->Emit(context);
    if (!isEmitted)
    {
        Fail(GraphCompileResult::NodeFailed, node.m_id, type.m_name + " cannot be emitted");
    }
    m_currentNode = previous;
    return CanContinue();
}

std::string GraphCodeSession::Impl::MakeName(const std::string& pinName, NodeId node)
{
    std::string name;
    for (const char character : pinName)
    {
        const bool isKept = (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z') ||
                            (character >= '0' && character <= '9');
        name.push_back(isKept ? character : '_');
    }
    if (name.empty() || (name.front() >= '0' && name.front() <= '9'))
    {
        name.insert(name.begin(), 'v');
    }
    name += "_" + std::to_string(node.m_value);
    if (m_names.insert(name).second)
    {
        return name;
    }
    // Emitted again, or two pins whose names differ only in other characters.
    std::uint32_t& suffix = m_nameSuffixes[name];
    std::string candidate;
    do
    {
        candidate = name + "_" + std::to_string(++suffix);
    } while (!m_names.insert(candidate).second);
    return candidate;
}

std::string GraphCodeSession::Impl::GetInput(const GraphNode& node, std::uint32_t input, std::uint32_t index)
{
    if (!CanContinue())
    {
        return {};
    }
    const NodeGraphSchema& schema = m_graph->GetSchema();
    const NodeType& type = *node.m_type;
    const std::span<const GraphConnection> incoming = m_graph->GetIncoming(node.m_id, input);
    const bool isValid = input < type.m_inputs.size() &&
                         schema.FindPinType(type.m_inputs[input].m_type)->m_kind == PinKind::Value &&
                         index < (incoming.empty() ? 1 : incoming.size());
    REALITY_ASSERT_MSG(isValid, "The value of the input does not exist");
    if (!isValid)
    {
        Fail(GraphCompileResult::NodeFailed, node.m_id, type.m_name + " asked for an input that does not exist");
        return {};
    }

    const PinDesc& pin = type.m_inputs[input];
    const PinType& pinType = *schema.FindPinType(pin.m_type);
    if (incoming.empty())
    {
        if (pinType.m_valueType == GraphValueType::None)
        {
            Fail(GraphCompileResult::MissingInput, node.m_id, PinText(type, pin) + " is not connected");
            return {};
        }
        std::optional<std::string> literal = m_language->FormatLiteral(pinType, node.m_inputValues[input]);
        if (!literal)
        {
            Fail(GraphCompileResult::UnsupportedValue, node.m_id, "No literal for " + PinText(type, pin));
            return {};
        }
        return std::move(*literal);
    }

    const GraphConnection& connection = incoming[index];
    const auto found = m_variables.find(MakeKey(connection.m_fromNode, connection.m_output));
    const GraphNode& source = *m_graph->FindNode(connection.m_fromNode);
    const PinDesc& sourcePin = source.m_type->m_outputs[connection.m_output];
    if (found == m_variables.end() || !IsVisible(found->second.m_isFlowNode, found->second.m_epoch))
    {
        if (IsEmitted(source.m_id))
        {
            Fail(GraphCompileResult::NodeFailed, source.m_id,
                 PinText(*source.m_type, sourcePin) + " is used but was not set");
        }
        else
        {
            Fail(GraphCompileResult::ValueNotAvailable, node.m_id,
                 PinText(*source.m_type, sourcePin) + " is not available in " + PinText(type, pin));
        }
        return {};
    }

    if (sourcePin.m_type == pin.m_type)
    {
        return found->second.m_expression;
    }
    std::optional<std::string> converted =
        m_language->Convert(*schema.FindPinType(sourcePin.m_type), pinType, found->second.m_expression);
    if (!converted)
    {
        Fail(GraphCompileResult::UnsupportedConversion, node.m_id,
             "No conversion from " + PinText(*source.m_type, sourcePin) + " to " + PinText(type, pin));
        return {};
    }
    return std::move(*converted);
}

void GraphCodeSession::Impl::SetOutput(const GraphNode& node, std::uint32_t output, std::string_view expression,
                                       bool isInline)
{
    if (!CanContinue())
    {
        return;
    }
    const NodeGraphSchema& schema = m_graph->GetSchema();
    const NodeType& type = *node.m_type;
    const bool isValid = output < type.m_outputs.size() &&
                         schema.FindPinType(type.m_outputs[output].m_type)->m_kind == PinKind::Value;
    REALITY_ASSERT_MSG(isValid, "The output does not exist or has no value");
    if (!isValid)
    {
        Fail(GraphCompileResult::NodeFailed, node.m_id, type.m_name + " set an output that does not exist");
        return;
    }

    // Without a record if the emitter closed a scope that it had not opened.
    const auto emitted = m_nodes.find(node.m_id.m_value);
    const std::uint64_t epoch = emitted != m_nodes.end() ? emitted->second.m_epoch : m_epoch;
    Variable variable{std::string(expression), epoch, type.m_isFlowNode};
    if (!isInline || expression.size() > kMaxInlineLength)
    {
        const PinDesc& pin = type.m_outputs[output];
        const std::string name = MakeName(pin.m_name, node.m_id);
        if (!AddBodyLine(m_language->DeclareVariable(*schema.FindPinType(pin.m_type), name, expression)))
        {
            return;
        }
        variable.m_expression = name;
    }
    SetVariable(MakeKey(node.m_id, output), std::move(variable));
}

void GraphCodeSession::Impl::CloseScope()
{
    while (m_changes.size() > m_scopes.back())
    {
        Change& change = m_changes.back();
        if (change.m_isNode)
        {
            const auto node = static_cast<std::uint32_t>(change.m_key);
            if (change.m_node)
            {
                m_nodes.insert_or_assign(node, *change.m_node);
            }
            else
            {
                m_nodes.erase(node);
            }
        }
        else if (change.m_variable)
        {
            m_variables.insert_or_assign(change.m_key, std::move(*change.m_variable));
        }
        else
        {
            m_variables.erase(change.m_key);
        }
        m_changes.pop_back();
    }
    m_scopes.pop_back();
}

GraphCodeSession::GraphCodeSession(const NodeGraph& graph, const NodeImplementationRegistry<INodeEmitter>& emitters,
                                   const ICodeLanguage& language, void* userData)
    : m_impl(std::make_unique<Impl>(*this, graph, emitters, language, userData))
{
}

GraphCodeSession::~GraphCodeSession() = default;

bool GraphCodeSession::EmitNode(NodeId node)
{
    if (!m_impl->CanContinue())
    {
        return false;
    }
    if (m_impl->m_graph->FindNode(node) == nullptr)
    {
        return m_impl->Fail(GraphCompileResult::UnknownNode, node, "The requested node is not in the graph");
    }
    for (const NodeId id : GraphTopology::SortUpstream(*m_impl->m_graph, std::span(&node, 1)))
    {
        const GraphNode& current = *m_impl->m_graph->FindNode(id);
        // Flow nodes run when their walker says so, and visible value nodes are not repeated.
        const bool isSkipped = current.m_type->m_isFlowNode ? id != node : m_impl->IsEmitted(id);
        if (!isSkipped && !m_impl->Emit(current))
        {
            return false;
        }
    }
    return true;
}

bool GraphCodeSession::BeginScope(std::string_view openLine)
{
    if (!m_impl->CanContinue() || (!openLine.empty() && !m_impl->AddBodyLine(openLine)))
    {
        return false;
    }
    m_impl->m_scopes.push_back(m_impl->m_changes.size());
    return true;
}

bool GraphCodeSession::EndScope(std::string_view closeLine)
{
    if (!m_impl->CanContinue())
    {
        return false;
    }
    if (m_impl->m_scopes.empty())
    {
        return m_impl->Fail(GraphCompileResult::UnbalancedScope, {}, "A scope is closed that was not opened");
    }
    m_impl->CloseScope();
    return closeLine.empty() || m_impl->AddBodyLine(closeLine);
}

void GraphCodeSession::ForgetValueNodes()
{
    ++m_impl->m_epoch;
}

bool GraphCodeSession::AddLine(std::string_view line)
{
    return m_impl->CanContinue() && m_impl->AddBodyLine(line);
}

const GraphCompileError& GraphCodeSession::GetError() const noexcept
{
    return m_impl->m_error;
}

std::optional<GeneratedCode> GraphCodeSession::Finish()
{
    if (!m_impl->CanContinue())
    {
        return std::nullopt;
    }
    if (!m_impl->m_scopes.empty())
    {
        m_impl->Fail(GraphCompileResult::UnbalancedScope, {}, "A scope is still open");
        return std::nullopt;
    }
    m_impl->m_isFinished = true;
    return std::move(m_impl->m_code);
}

} // namespace reality::core
