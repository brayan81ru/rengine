#include <RealityCore/NodeGraph/GraphProgram.h>
#include <RealityCore/NodeGraph/GraphProgramState.h>
#include <RealityCore/NodeGraph/NodeEvaluationContext.h>
#include <RealityCore/NodeGraph/NodeGraph.h>

#include "AllocationCounter.h"
#include "ScopedAssertRecorder.h"
#include "TestGraphSchema.h"
#include "TestNodeEvaluator.h"

#include <doctest/doctest.h>

#include <atomic>
#include <memory>
#include <thread>
#include <vector>

using namespace reality::core;
using Schema = TestGraphSchema;

namespace
{

using Registry = NodeImplementationRegistry<INodeEvaluator>;

void Register(Registry& registry, std::string_view type, TestNodeEvaluator::Function function)
{
    registry.Add(type, std::make_unique<TestNodeEvaluator>(function));
}

Registry MakeEvaluators()
{
    Registry registry(Schema::Get());
    Register(registry, "Const.Float",
             [](NodeEvaluationContext& context)
             {
                 context.SetOutput(0, context.GetProperty(0));
                 return true;
             });
    Register(registry, "Const.Int",
             [](NodeEvaluationContext& context)
             {
                 context.SetOutput(0, context.GetProperty(0));
                 return true;
             });
    Register(registry, "Add.Float",
             [](NodeEvaluationContext& context)
             {
                 context.SetOutput(0, context.GetInputAs<float>(0) + context.GetInputAs<float>(1));
                 return true;
             });
    Register(registry, "Sum.Float",
             [](NodeEvaluationContext& context)
             {
                 float sum = 0.0f;
                 for (std::uint32_t index = 0; index < context.GetInputCount(0); ++index)
                 {
                     sum = sum * 10.0f + context.GetInputAs<float>(0, index);
                 }
                 context.SetOutput(0, context.IsConnected(0) ? sum : -1.0f);
                 return true;
             });
    Register(registry, "Scale.Vec3",
             [](NodeEvaluationContext& context)
             {
                 context.SetOutput(0, context.GetInputAs<glm::vec3>(0) * context.GetInputAs<float>(1));
                 return true;
             });
    Register(registry, "Output.Float", [](NodeEvaluationContext& context) {
        // The user data is a flag that makes the node fail.
        const bool* const shouldFail = context.GetUserData<bool>();
        return shouldFail == nullptr || !*shouldFail;
    });
    Register(registry, "Texture", [](NodeEvaluationContext&) { return true; });
    Register(registry, "Sample", [](NodeEvaluationContext&) { return true; });
    Register(registry, "Flow.Print", [](NodeEvaluationContext&) { return true; });
    return registry;
}

} // namespace

TEST_CASE("GraphProgram: evaluates values, constants, conversions and multiple inputs")
{
    const Registry evaluators = MakeEvaluators();
    NodeGraph graph(Schema::Get());
    const NodeId integer = Schema::Add(graph, "Const.Int");     // 2
    const NodeId constant = Schema::Add(graph, "Const.Float");  // 1
    const NodeId add = Schema::Add(graph, "Add.Float");         // 2 + 4
    const NodeId sum = Schema::Add(graph, "Sum.Float");         // 1 * 10 + 6
    const NodeId scale = Schema::Add(graph, "Scale.Vec3");      // vec3(1) * 16
    const NodeId loose = Schema::Add(graph, "Sum.Float");       // Not connected.
    graph.SetInputValue(add, 1, 4.0f);
    Schema::Connect(graph, integer, "Value", add, "A");
    Schema::Connect(graph, add, "Result", sum, "Values");
    Schema::Connect(graph, constant, "Value", sum, "Values");
    Schema::Connect(graph, constant, "Value", scale, "Vector");
    Schema::Connect(graph, sum, "Result", scale, "Scale");

    const NodeId roots[] = {scale, loose};
    GraphCompileError error;
    std::optional<GraphProgram> program = GraphProgram::Compile(graph, roots, evaluators, error);
    REQUIRE(program);
    CHECK(error.m_result == GraphCompileResult::Success);
    graph = NodeGraph(Schema::Get()); // The program does not need it.

    GraphProgramState state;
    CHECK(program->FindOutput(state, scale, 0) == nullptr);
    REQUIRE(program->Evaluate(state));
    CHECK_FALSE(state.GetFailedNode());
    CHECK(std::get<float>(*program->FindOutput(state, sum, 0)) == 16.0f);
    CHECK(std::get<glm::vec3>(*program->FindOutput(state, scale, 0)) == glm::vec3(16.0f));
    CHECK(std::get<float>(*program->FindOutput(state, loose, 0)) == -1.0f);
    CHECK(program->FindOutput(state, scale, 1) == nullptr);
    CHECK(program->FindOutput(state, NodeId{40}, 0) == nullptr);

    const std::size_t before = AllocationCounter::GetCount();
    bool isOk = true;
    for (int repetition = 0; repetition < 100; ++repetition)
    {
        isOk = program->Evaluate(state) && isOk;
    }
    const std::size_t after = AllocationCounter::GetCount();
    CHECK(isOk);
    CHECK(after == before);

    GraphProgram moved = std::move(*program);
    std::atomic<int> failures = 0;
    std::vector<std::thread> threads;
    for (int thread = 0; thread < 4; ++thread)
    {
        threads.emplace_back(
            [&]
            {
                GraphProgramState own;
                for (int repetition = 0; repetition < 1000; ++repetition)
                {
                    if (!moved.Evaluate(own) ||
                        std::get<glm::vec3>(*moved.FindOutput(own, scale, 0)) != glm::vec3(16.0f))
                    {
                        ++failures;
                    }
                }
            });
    }
    for (std::thread& thread : threads)
    {
        thread.join();
    }
    CHECK(failures == 0);
}

TEST_CASE("GraphProgram: a node that fails stops the evaluation")
{
    const Registry evaluators = MakeEvaluators();
    NodeGraph graph(Schema::Get());
    const NodeId output = Schema::Add(graph, "Output.Float");
    GraphCompileError error;
    const NodeId roots[] = {output};
    const std::optional<GraphProgram> program = GraphProgram::Compile(graph, roots, evaluators, error);
    REQUIRE(program);

    GraphProgramState state;
    bool shouldFail = true;
    CHECK_FALSE(program->Evaluate(state, &shouldFail));
    CHECK(state.GetFailedNode() == output);
    shouldFail = false;
    CHECK(program->Evaluate(state, &shouldFail));
    CHECK_FALSE(state.GetFailedNode());
}

TEST_CASE("GraphProgram: an output of another type or not set makes the evaluation fail")
{
    Registry evaluators(Schema::Get());
    Register(evaluators, "Const.Float",
             [](NodeEvaluationContext& context)
             {
                 context.SetOutput(0, 1.0);
                 return true;
             });
    Register(evaluators, "Const.Int", [](NodeEvaluationContext&) { return true; });

    for (const char* const type : {"Const.Float", "Const.Int"})
    {
        NodeGraph graph(Schema::Get());
        const NodeId node = Schema::Add(graph, type);
        GraphCompileError error;
        const NodeId roots[] = {node};
        const std::optional<GraphProgram> program = GraphProgram::Compile(graph, roots, evaluators, error);
        REQUIRE(program);
        const ScopedAssertRecorder recorder;
        GraphProgramState state;
        CHECK_FALSE(program->Evaluate(state));
        CHECK(state.GetFailedNode() == node);
        CHECK(program->FindOutput(state, node, 0) == nullptr);
        CHECK(recorder.GetCount() == (REALITY_SHIPPING ? 0 : 1));
    }
}

TEST_CASE("GraphProgram: every reason not to compile")
{
    const Registry evaluators = MakeEvaluators();
    NodeGraph graph(Schema::Get());
    const NodeId sample = Schema::Add(graph, "Sample");
    const NodeId texture = Schema::Add(graph, "Texture");
    const NodeId vector = Schema::Add(graph, "Const.Vec3"); // No evaluator.
    const NodeId print = Schema::Add(graph, "Flow.Print");

    const auto compile = [&](NodeId root)
    {
        GraphCompileError error;
        const NodeId roots[] = {root};
        CHECK_FALSE(GraphProgram::Compile(graph, roots, evaluators, error));
        return error;
    };
    CHECK(compile(NodeId{99}).m_result == GraphCompileResult::UnknownNode);
    CHECK(compile(vector).m_result == GraphCompileResult::MissingImplementation);
    CHECK(compile(sample).m_result == GraphCompileResult::MissingInput);
    CHECK(compile(sample).m_node == sample);
    CHECK(compile(texture).m_result == GraphCompileResult::MissingInput);
    CHECK(compile(print).m_result == GraphCompileResult::FlowNotSupported);
    CHECK(compile(print).m_message == "Flow node Flow.Print");
}
