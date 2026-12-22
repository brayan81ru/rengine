#pragma once

#include <RealityCore/NodeGraph/GraphCodeSession.h>
#include <RealityCore/NodeGraph/GraphNode.h>

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace reality::core
{

struct PinType;

// State of a generation, shared with NodeEmitContext.
struct GraphCodeSession::Impl
{
    // A node that was emitted. A value node is visible while its epoch is the current one.
    struct EmittedNode
    {
        std::uint64_t m_epoch = 0;
        bool m_isFlowNode = false;
    };

    // The expression of an output.
    struct Variable
    {
        std::string m_expression;
        std::uint64_t m_epoch = 0;
        bool m_isFlowNode = false;
    };

    // What a scope changed, to undo it when it closes.
    struct Change
    {
        std::uint64_t m_key = 0;
        std::optional<EmittedNode> m_node; // Previous value of m_nodes, if m_isNode.
        std::optional<Variable> m_variable;
        bool m_isNode = false;
    };

    Impl(GraphCodeSession& session, const NodeGraph& graph,
         const NodeImplementationRegistry<INodeEmitter>& emitters, const ICodeLanguage& language,
         void* userData) noexcept
        : m_session(&session)
        , m_graph(&graph)
        , m_emitters(&emitters)
        , m_language(&language)
        , m_userData(userData)
    {
    }

    bool CanContinue() const noexcept { return !m_isFinished && m_error.m_result == GraphCompileResult::Success; }

    // Only the first error is kept. Returns false.
    bool Fail(GraphCompileResult result, NodeId node, std::string message);

    bool IsVisible(bool isFlowNode, std::uint64_t epoch) const noexcept { return isFlowNode || epoch == m_epoch; }
    bool IsEmitted(NodeId node) const noexcept;

    bool Emit(const GraphNode& node);
    void SetNode(std::uint32_t node, EmittedNode value);
    void SetVariable(std::uint64_t key, std::optional<Variable> value);
    void CloseScope();

    // false, after failing, if the line has line breaks.
    bool AddBodyLine(std::string_view line);
    void AddPrelude(std::string_view key, std::string_view text);

    std::string GetInput(const GraphNode& node, std::uint32_t input, std::uint32_t index);
    void SetOutput(const GraphNode& node, std::uint32_t output, std::string_view expression, bool isInline);

    std::string MakeName(const std::string& pinName, NodeId node);

    static std::uint64_t MakeKey(NodeId node, std::uint32_t output) noexcept
    {
        return (static_cast<std::uint64_t>(node.m_value) << 32) | output;
    }

    GraphCodeSession* m_session; // For the contexts of the emitters.
    const NodeGraph* m_graph;
    const NodeImplementationRegistry<INodeEmitter>* m_emitters;
    const ICodeLanguage* m_language;
    void* m_userData;

    GeneratedCode m_code;
    GraphCompileError m_error;
    std::map<std::string, std::string, std::less<>> m_preludeTexts; // By key.
    std::unordered_map<std::uint32_t, EmittedNode> m_nodes;
    std::unordered_map<std::uint64_t, Variable> m_variables;
    std::unordered_set<std::string> m_names;
    std::unordered_map<std::string, std::uint32_t> m_nameSuffixes; // Next one to try for each name.
    std::vector<Change> m_changes;
    std::vector<std::size_t> m_scopes; // Size of m_changes when each one was opened.
    std::uint64_t m_epoch = 0;
    NodeId m_currentNode; // The one being emitted, if any.
    bool m_isFinished = false;
};

} // namespace reality::core
