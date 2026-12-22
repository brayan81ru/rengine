#include <RealityCore/NodeGraph/GraphCodeSession.h>
#include <RealityCore/NodeGraph/GraphProgram.h>
#include <RealityCore/NodeGraph/GraphProgramState.h>
#include <RealityCore/NodeGraph/GraphTopology.h>
#include <RealityCore/NodeGraph/NodeEmitContext.h>
#include <RealityCore/NodeGraph/NodeEvaluationContext.h>
#include <RealityCore/NodeGraph/NodeGraph.h>
#include <RealityCore/NodeGraph/NodeGraphSerializer.h>

#include "BraceTestLanguage.h"
#include "TestGraphSchema.h"
#include "TestNodeEmitter.h"
#include "TestNodeEvaluator.h"

#include <doctest/doctest.h>

#include <memory>

using namespace reality::core;
using Schema = TestGraphSchema;

namespace
{

constexpr std::uint32_t kLength = 100000;

} // namespace

TEST_CASE("NodeGraph: a chain of 100000 nodes is loaded, sorted, run and generated without recursion")
{
    NodeGraphData data;
    for (std::uint32_t id = 1; id <= kLength; ++id)
    {
        data.m_nodes.push_back(NodeData{id, "Add.Float", 1, {}, {}, {}});
        if (id > 1)
        {
            data.m_connections.push_back({id - 1, "Result", id, "A"});
        }
    }
    data.m_nextNodeId = kLength + 1;

    NodeGraph graph(Schema::Get());
    REQUIRE(NodeGraphSerializer::Load(data, graph).m_result == GraphLoadResult::Success);
    CHECK(GraphTopology::Sort(graph).size() == kLength);
    const NodeId roots[] = {NodeId{kLength}};
    CHECK(GraphTopology::SortUpstream(graph, roots).size() == kLength);
    CHECK(graph.CanConnect({NodeId{1}, 1, NodeId{kLength}, 0}) == GraphEditResult::WouldCreateCycle);

    NodeImplementationRegistry<INodeEvaluator> evaluators(Schema::Get());
    evaluators.Add("Add.Float", std::make_unique<TestNodeEvaluator>([](NodeEvaluationContext& context) {
                       context.SetOutput(0, context.GetInputAs<float>(0) + 1.0f);
                       return true;
                   }));
    GraphCompileError error;
    const std::optional<GraphProgram> program = GraphProgram::Compile(graph, roots, evaluators, error);
    REQUIRE(program);
    GraphProgramState state;
    REQUIRE(program->Evaluate(state));
    CHECK(std::get<float>(*program->FindOutput(state, NodeId{kLength}, 0)) == static_cast<float>(kLength));

    NodeImplementationRegistry<INodeEmitter> emitters(Schema::Get());
    emitters.Add("Add.Float", std::make_unique<TestNodeEmitter>([](NodeEmitContext& context) {
                     context.SetOutput(0, context.GetInput(0) + " + 1.0");
                     return true;
                 }));
    const BraceTestLanguage language;
    GraphCodeSession session(graph, emitters, language);
    REQUIRE(session.EmitNode(NodeId{kLength}));
    const std::optional<GeneratedCode> code = session.Finish();
    REQUIRE(code);
    CHECK(code->m_body.size() == kLength);

    data.m_connections.push_back({kLength, "Result", 1, "A"});
    const GraphLoadError cycle = NodeGraphSerializer::Load(std::move(data), graph);
    CHECK(cycle.m_connectResult == GraphEditResult::WouldCreateCycle);
    CHECK(graph.GetNodes().size() == kLength);
}

TEST_CASE("NodeGraph: a long chain can be built connection by connection")
{
    NodeGraph graph(Schema::Get());
    for (std::uint32_t index = 0; index < kLength; ++index)
    {
        Schema::Add(graph, "Add.Float");
    }
    bool isOk = true;
    for (std::uint32_t id = 1; id < kLength; ++id)
    {
        isOk = graph.Connect({NodeId{id}, 0, NodeId{id + 1}, 0}) == GraphEditResult::Success && isOk;
    }
    CHECK(isOk);
    CHECK(GraphTopology::Sort(graph).front().m_value == kLength);
}
