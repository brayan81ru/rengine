#pragma once

#include <RealityCore/NodeGraph/GraphNode.h>
#include <RealityCore/NodeGraph/GraphValue.h>
#include <RealityCore/NodeGraph/NodeId.h>

#include <cstdint>
#include <string>
#include <string_view>
#include <variant>

namespace reality::core
{

class GraphCodeSession;

// What an INodeEmitter sees of its node. Pins and properties are indices in its NodeType, and must exist.
// Lifetime: only during the call.
class NodeEmitContext
{
public:
    NodeEmitContext(const NodeEmitContext&) = delete;
    NodeEmitContext& operator=(const NodeEmitContext&) = delete;

    const GraphNode& GetNode() const noexcept { return *m_node; }

    // Values of an input, as in NodeEvaluationContext. Each is an expression already converted to the type of the pin,
    // which can be used as an operand without more parentheses.
    // If there is none, as in an unconnected texture, the session fails and the text is empty: check IsConnected
    // first when the input is optional.
    std::uint32_t GetInputCount(std::uint32_t input) const noexcept;
    std::string GetInput(std::uint32_t input, std::uint32_t index = 0);
    bool IsConnected(std::uint32_t input) const noexcept;

    template <class T>
    const T& GetPropertyAs(std::uint32_t property) const
    {
        return std::get<T>(m_node->m_properties[property]);
    }

    // Stores the expression in a new variable, so that it is computed once however many nodes use it.
    void SetOutput(std::uint32_t output, std::string_view expression);

    // Copies the expression into each use: for names and constants. It must be an operand on its own, with parentheses
    // if it needs them. Longer than GraphCodeSession::kMaxInlineLength, it is stored as with SetOutput.
    void SetOutputInline(std::uint32_t output, std::string_view expression);

    // A statement: one line, without line breaks. The session adds the indentation and remembers the node.
    void AddLine(std::string_view line);

    // Code that goes once outside the body, whatever the number of nodes that ask for it: a helper function, an
    // include. It may have several lines. The key identifies it.
    void AddPrelude(std::string_view key, std::string_view text);

    // The session, for nodes that contain others: the emitter of a branch reads its inputs, opens a scope, lets the
    // walker of its module emit the nodes of that path, and closes it. Do not call GetInput after that.
    GraphCodeSession& GetSession() noexcept { return *m_session; }

    // As NodeEvaluationContext::GetUserData, with what was given to the session.
    template <class T>
    T* GetUserData() const noexcept
    {
        return static_cast<T*>(GetRawUserData());
    }

    // Makes the session fail with that message. Returns false, for "return context.Fail(...)".
    bool Fail(std::string_view message);

private:
    friend class GraphCodeSession;

    NodeEmitContext(GraphCodeSession& session, const GraphNode& node) noexcept
        : m_session(&session)
        , m_node(&node)
    {
    }

    void* GetRawUserData() const noexcept;

    GraphCodeSession* m_session;
    const GraphNode* m_node;
};

} // namespace reality::core
