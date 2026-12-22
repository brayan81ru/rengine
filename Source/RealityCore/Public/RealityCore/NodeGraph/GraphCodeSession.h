#pragma once

#include <RealityCore/NodeGraph/GeneratedCode.h>
#include <RealityCore/NodeGraph/GraphCompileError.h>
#include <RealityCore/NodeGraph/INodeEmitter.h>
#include <RealityCore/NodeGraph/NodeId.h>
#include <RealityCore/NodeGraph/NodeImplementationRegistry.h>

#include <cstddef>
#include <memory>
#include <optional>
#include <string_view>

namespace reality::core
{

class ICodeLanguage;
class NodeGraph;

// Generation backend: writes the body of one function from a graph, in any language.
//
// A graph of values, such as a material, needs one call for its output node:
//
//   GraphCodeSession session(graph, emitters, hlsl, &materialResources);
//   session.EmitNode(surfaceNode); // Its emitter writes "surface.roughness = ...;" for each input.
//   std::optional<GeneratedCode> code = session.Finish(); // Goes inside the shader base.
//
// A graph with flow, such as a script, is walked by its own module, which emits each flow node in order and opens
// scopes for branches and loops. The session only takes care of the values that those nodes need.
//
// Deterministic: the code depends only on the graph and the calls. Names of variables come from the output pin and the
// id of the node, "Color_4", with only ASCII letters, digits and '_', and are unique in the session.
//
// The first error stops the session: later calls do nothing and return false.
//
// Ownership: owns the code until Finish. The arguments of the constructor must outlive it, and the graph not change.
// Threads: a temporary of one thread. Different sessions may share their arguments, except userData.
class GraphCodeSession
{
public:
    // Characters of an expression that NodeEmitContext::SetOutputInline copies. It bounds the size of the code, which
    // could otherwise double in each node of a chain.
    static constexpr std::size_t kMaxInlineLength = 128;

    GraphCodeSession(const NodeGraph& graph, const NodeImplementationRegistry<INodeEmitter>& emitters,
                     const ICodeLanguage& language, void* userData = nullptr);
    ~GraphCodeSession();

    GraphCodeSession(const GraphCodeSession&) = delete;
    GraphCodeSession& operator=(const GraphCodeSession&) = delete;

    // Emits the value nodes that it needs and are not visible yet, in the order of GraphTopology::SortUpstream, and
    // then the node. A value node that is visible is not repeated; a flow node is emitted in every call.
    bool EmitNode(NodeId node);

    // A block: its first and last lines, "{" and "}", and one more level of indentation between them. The values
    // emitted inside are not visible after it. An empty line text writes no line.
    bool BeginScope(std::string_view openLine);
    bool EndScope(std::string_view closeLine);

    // Makes the value nodes emitted so far be emitted again when needed. For languages with side effects: call it
    // before each flow node, so that it does not see variables read before the previous one. The outputs of flow nodes
    // remain visible.
    void ForgetValueNodes();

    // A line of the caller, attributed to the node being emitted, if any.
    bool AddLine(std::string_view line);

    // Success while there is no error.
    const GraphCompileError& GetError() const noexcept;

    // Ends the session. Empty result if there was an error or a scope is open.
    [[nodiscard]] std::optional<GeneratedCode> Finish();

private:
    friend class NodeEmitContext;

    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace reality::core
