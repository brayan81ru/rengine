#include <RealityCore/NodeGraph/CodeNumber.h>
#include <RealityCore/NodeGraph/GraphCodeSession.h>
#include <RealityCore/NodeGraph/NodeEmitContext.h>
#include <RealityCore/NodeGraph/NodeGraph.h>
#include <RealityCore/NodeGraph/NodeGraphSchema.h>

#include "BraceTestLanguage.h"
#include "ListTestLanguage.h"
#include "ScopedAssertRecorder.h"
#include "TestGraphSchema.h"
#include "TestNodeEmitter.h"

#include <doctest/doctest.h>

#include <memory>
#include <string>
#include <vector>

using namespace reality::core;
using Schema = TestGraphSchema;

namespace
{

using Registry = NodeImplementationRegistry<INodeEmitter>;

// What the emitters of the flow nodes need to walk the graph.
struct Walker
{
    const NodeGraph* m_graph = nullptr;
    std::string m_open;  // Around the condition of a branch.
    std::string m_close;
    std::string m_else;
    std::string m_end;

    // Emits the flow node that an output leads to, and those after it.
    void Follow(GraphCodeSession& session, NodeId node, std::uint32_t output) const
    {
        for (const GraphConnection& connection : m_graph->GetOutgoing(node, output))
        {
            const NodeId next = connection.m_toNode;
            session.ForgetValueNodes();
            if (session.EmitNode(next) && m_graph->FindNode(next)->m_type->m_name != "Flow.Branch")
            {
                Follow(session, next, 0);
            }
        }
    }
};

void Register(Registry& registry, std::string_view type, TestNodeEmitter::Function function)
{
    registry.Add(type, std::make_unique<TestNodeEmitter>(function));
}

Registry MakeEmitters()
{
    Registry registry(Schema::Get());
    Register(registry, "Const.Float",
             [](NodeEmitContext& context)
             {
                 context.SetOutputInline(0, CodeNumber::Format(context.GetPropertyAs<float>(0)));
                 return true;
             });
    Register(registry, "Const.Int",
             [](NodeEmitContext& context)
             {
                 context.SetOutputInline(0, std::to_string(context.GetPropertyAs<std::int64_t>(0)));
                 return true;
             });
    Register(registry, "Const.Vec3",
             [](NodeEmitContext& context)
             {
                 context.SetOutput(0, "origin");
                 return true;
             });
    Register(registry, "Add.Float",
             [](NodeEmitContext& context)
             {
                 context.AddPrelude("add", "fn add(a, b)\n    a + b\n");
                 context.SetOutput(0, "add(" + context.GetInput(0) + ", " + context.GetInput(1) + ")");
                 return true;
             });
    Register(registry, "Sum.Float",
             [](NodeEmitContext& context)
             {
                 std::string sum;
                 for (std::uint32_t index = 0; index < context.GetInputCount(0); ++index)
                 {
                     sum += (index == 0 ? "" : " + ") + context.GetInput(0, index);
                 }
                 context.SetOutput(0, sum);
                 return true;
             });
    Register(registry, "Scale.Vec3",
             [](NodeEmitContext& context)
             {
                 context.SetOutput(0, context.GetInput(0) + " * " + context.GetInput(1));
                 return true;
             });
    Register(registry, "Output.Float",
             [](NodeEmitContext& context)
             {
                 context.AddLine("out = " + context.GetInput(0) + ";");
                 return true;
             });
    Register(registry, "Output.Color",
             [](NodeEmitContext& context)
             {
                 context.AddLine("color = " + context.GetInput(0) + ";");
                 return true;
             });
    Register(registry, "Texture", [](NodeEmitContext&) { return true; }); // Leaves its output unset.
    Register(registry, "Sample",
             [](NodeEmitContext& context)
             {
                 context.SetOutput(0, context.IsConnected(0) ? "sample(" + context.GetInput(0) + ")" : "black");
                 return true;
             });
    Register(registry, "Text", [](NodeEmitContext& context) { return context.Fail("no text here"); });
    Register(registry, "Single.Float", [](NodeEmitContext&) { return false; });
    Register(registry, "Settings",
             [](NodeEmitContext& context)
             {
                 context.AddPrelude("shared", "one");
                 context.AddPrelude("shared", "two");
                 return true;
             });
    Register(registry, "Upgraded",
             [](NodeEmitContext& context)
             {
                 context.AddLine("two\nlines");
                 return true;
             });
    Register(registry, "Flow.Start", [](NodeEmitContext&) { return true; });
    Register(registry, "Flow.Print",
             [](NodeEmitContext& context)
             {
                 context.AddLine("print(" + context.GetInput(1) + ");");
                 return true;
             });
    Register(registry, "Flow.Read",
             [](NodeEmitContext& context)
             {
                 context.SetOutput(1, "read()");
                 return true;
             });
    Register(registry, "Flow.Branch",
             [](NodeEmitContext& context)
             {
                 const Walker& walker = *context.GetUserData<Walker>();
                 const std::string condition = context.GetInput(1);
                 const NodeId node = context.GetNode().m_id;
                 GraphCodeSession& session = context.GetSession();
                 session.BeginScope(walker.m_open + condition + walker.m_close);
                 walker.Follow(session, node, 0);
                 session.EndScope("");
                 session.BeginScope(walker.m_else);
                 walker.Follow(session, node, 1);
                 return session.EndScope(walker.m_end);
             });
    return registry;
}

std::string Join(const std::vector<GeneratedLine>& lines)
{
    std::string text;
    for (const GeneratedLine& line : lines)
    {
        text += line.m_text + "\n";
    }
    return text;
}

// A shared adder feeds both inputs of another one. isReversed changes the order of the edits.
NodeGraph MakeValueGraph(bool isReversed)
{
    NodeGraph graph(Schema::Get());
    const NodeId constant = Schema::Add(graph, "Const.Float"); // 1
    const NodeId shared = Schema::Add(graph, "Add.Float");     // 2
    const NodeId twice = Schema::Add(graph, "Add.Float");      // 3
    const NodeId scale = Schema::Add(graph, "Scale.Vec3");     // 4
    const NodeId color = Schema::Add(graph, "Output.Color");   // 5
    const auto first = [&]
    {
        Schema::Connect(graph, constant, "Value", shared, "A");
        graph.SetInputValue(shared, 1, 0.5f);
        graph.SetInputValue(scale, 0, glm::vec3(1.0f, 0.25f, -2.0f));
    };
    const auto second = [&]
    {
        Schema::Connect(graph, shared, "Result", twice, "A");
        Schema::Connect(graph, shared, "Result", twice, "B");
        Schema::Connect(graph, twice, "Result", scale, "Scale");
        Schema::Connect(graph, scale, "Result", color, "Value");
    };
    if (isReversed)
    {
        second();
        first();
    }
    else
    {
        first();
        second();
    }
    return graph;
}

} // namespace

TEST_CASE("GraphCodeSession: the text of a graph of values")
{
    const Registry emitters = MakeEmitters();
    const BraceTestLanguage language;
    for (const bool isReversed : {false, true})
    {
        const NodeGraph graph = MakeValueGraph(isReversed);
        GraphCodeSession session(graph, emitters, language);
        REQUIRE(session.EmitNode(NodeId{5}));
        const std::optional<GeneratedCode> code = session.Finish();
        REQUIRE(code);
        CHECK(Join(code->m_body) == "let Float Result_2 = add(1.0, 0.5);\n"
                                    "let Float Result_3 = add(Result_2, Result_2);\n"
                                    "let Vec3 Result_4 = vec3(1.0, 0.25, -2.0) * Result_3;\n"
                                    "color = Color(Result_4);\n");
        CHECK(Join(code->m_prelude) == "fn add(a, b)\n    a + b\n");
        CHECK(code->m_body[0].m_node == NodeId{2});
        CHECK(code->m_body[3].m_node == NodeId{5});
        CHECK(code->m_prelude[0].m_node == NodeId{2});

        CHECK(session.GetError().m_result == GraphCompileResult::Success);
        CHECK_FALSE(session.EmitNode(NodeId{5})); // The session is over.
        CHECK_FALSE(session.Finish());
    }
}

TEST_CASE("GraphCodeSession: the same graph in another language")
{
    const Registry emitters = MakeEmitters();
    const ListTestLanguage language;
    NodeGraph graph(Schema::Get());
    const NodeId constant = Schema::Add(graph, "Const.Float");
    const NodeId sum = Schema::Add(graph, "Sum.Float");
    const NodeId scale = Schema::Add(graph, "Scale.Vec3");
    Schema::Connect(graph, constant, "Value", sum, "Values");
    Schema::Connect(graph, constant, "Value", scale, "Vector");
    Schema::Connect(graph, sum, "Result", scale, "Scale");

    GraphCodeSession session(graph, emitters, language);
    REQUIRE(session.EmitNode(scale));
    REQUIRE(session.AddLine("done"));
    const std::optional<GeneratedCode> code = session.Finish();
    REQUIRE(code);
    CHECK(Join(code->m_body) == "(def Result_2 1.0)\n(def Result_3 (as Vec3 1.0) * Result_2)\ndone\n");
    CHECK_FALSE(code->m_body.back().m_node);
}

TEST_CASE("GraphCodeSession: nested branches in two languages")
{
    const Registry emitters = MakeEmitters();
    NodeGraph graph(Schema::Get());
    const NodeId start = Schema::Add(graph, "Flow.Start");   // 1
    const NodeId read = Schema::Add(graph, "Flow.Read");     // 2
    const NodeId outer = Schema::Add(graph, "Flow.Branch");  // 3
    const NodeId add = Schema::Add(graph, "Add.Float");      // 4
    const NodeId first = Schema::Add(graph, "Flow.Print");   // 5
    const NodeId inner = Schema::Add(graph, "Flow.Branch");  // 6
    const NodeId second = Schema::Add(graph, "Flow.Print");  // 7
    const NodeId last = Schema::Add(graph, "Flow.Print");    // 8
    Schema::Connect(graph, start, "Then", read, "In");
    Schema::Connect(graph, read, "Then", outer, "In");
    Schema::Connect(graph, read, "Result", add, "A");
    Schema::Connect(graph, outer, "True", first, "In");
    Schema::Connect(graph, add, "Result", first, "Value");
    Schema::Connect(graph, first, "Then", inner, "In");
    Schema::Connect(graph, inner, "False", second, "In");
    Schema::Connect(graph, add, "Result", second, "Value");
    Schema::Connect(graph, outer, "False", last, "In");
    Schema::Connect(graph, add, "Result", last, "Value");
    graph.SetInputValue(outer, 1, true);

    const BraceTestLanguage braces;
    const ListTestLanguage lists;
    Walker braceWalker{&graph, "if (", ") {", "} else {", "}"};
    Walker listWalker{&graph, "(if ", "", "(else", ")"};

    const auto generate = [&](const ICodeLanguage& language, Walker& walker)
    {
        GraphCodeSession session(graph, emitters, language, &walker);
        walker.Follow(session, start, 0);
        CHECK(session.GetError().m_result == GraphCompileResult::Success);
        const std::optional<GeneratedCode> code = session.Finish();
        REQUIRE(code);
        return Join(code->m_body);
    };

    // The adder is declared again in each scope, and after each flow node.
    CHECK(generate(braces, braceWalker) == "let Float Result_2 = read();\n"
                                           "if (true) {\n"
                                           "    let Float Result_4 = add(Result_2, 0.0);\n"
                                           "    print(Result_4);\n"
                                           "    if (false) {\n"
                                           "    } else {\n"
                                           "        let Float Result_4_1 = add(Result_2, 0.0);\n"
                                           "        print(Result_4_1);\n"
                                           "    }\n"
                                           "} else {\n"
                                           "    let Float Result_4_2 = add(Result_2, 0.0);\n"
                                           "    print(Result_4_2);\n"
                                           "}\n");
    CHECK(generate(lists, listWalker) == "(def Result_2 read())\n"
                                         "(if #t\n"
                                         "    (def Result_4 add(Result_2, 0.0))\n"
                                         "    print(Result_4);\n"
                                         "    (if #f\n"
                                         "    (else\n"
                                         "        (def Result_4_1 add(Result_2, 0.0))\n"
                                         "        print(Result_4_1);\n"
                                         "    )\n"
                                         "(else\n"
                                         "    (def Result_4_2 add(Result_2, 0.0))\n"
                                         "    print(Result_4_2);\n"
                                         ")\n");
}

TEST_CASE("GraphCodeSession: a value is visible in the inner scopes, not after its own")
{
    const Registry emitters = MakeEmitters();
    const BraceTestLanguage language;
    NodeGraph graph(Schema::Get());
    const NodeId add = Schema::Add(graph, "Add.Float");     // 1
    const NodeId print = Schema::Add(graph, "Flow.Print");  // 2
    const NodeId read = Schema::Add(graph, "Flow.Read");    // 3
    const NodeId use = Schema::Add(graph, "Flow.Print");    // 4
    Schema::Connect(graph, add, "Result", print, "Value");
    Schema::Connect(graph, read, "Result", use, "Value");

    {
        GraphCodeSession session(graph, emitters, language);
        CHECK(session.EmitNode(add));
        CHECK(session.BeginScope("{"));
        CHECK(session.EmitNode(print)); // The adder is not repeated.
        CHECK(session.EndScope("}"));
        session.ForgetValueNodes();
        CHECK(session.BeginScope("{"));
        CHECK(session.EmitNode(print));
        CHECK(session.EndScope("}"));
        CHECK(session.EmitNode(print)); // Declared again: that of the closed scope is gone.
        const std::optional<GeneratedCode> code = session.Finish();
        REQUIRE(code);
        CHECK(Join(code->m_body) == "let Float Result_1 = add(0.0, 0.0);\n"
                                    "{\n    print(Result_1);\n}\n"
                                    "{\n    let Float Result_1_1 = add(0.0, 0.0);\n    print(Result_1_1);\n}\n"
                                    "let Float Result_1_2 = add(0.0, 0.0);\n"
                                    "print(Result_1_2);\n");
    }
    {
        GraphCodeSession session(graph, emitters, language);
        CHECK_FALSE(session.EmitNode(use)); // The read did not run.
        CHECK(session.GetError().m_result == GraphCompileResult::ValueNotAvailable);
        CHECK(session.GetError().m_node == use);
    }
    {
        GraphCodeSession session(graph, emitters, language);
        CHECK(session.BeginScope("{"));
        CHECK(session.EmitNode(read));
        CHECK(session.EmitNode(use));
        CHECK(session.EndScope("}"));
        CHECK_FALSE(session.EmitNode(use));
        CHECK(session.GetError().m_result == GraphCompileResult::ValueNotAvailable);
    }
}

TEST_CASE("GraphCodeSession: every reason to fail, and the first one stays")
{
    const Registry emitters = MakeEmitters();
    const BraceTestLanguage language;
    NodeGraph graph(Schema::Get());
    const NodeId sample = Schema::Add(graph, "Sample");
    const NodeId output = Schema::Add(graph, "Output.Float");
    const NodeId integer = Schema::Add(graph, "Const.Int");
    const NodeId text = Schema::Add(graph, "Text");
    const NodeId single = Schema::Add(graph, "Single.Float");
    const NodeId settings = Schema::Add(graph, "Settings");
    const NodeId lines = Schema::Add(graph, "Upgraded");

    const auto run = [&](const NodeGraph& source, const Registry& registry, NodeId node)
    {
        GraphCodeSession session(source, registry, language);
        CHECK_FALSE(session.EmitNode(node));
        const GraphCompileError error = session.GetError();
        CHECK_FALSE(session.EmitNode(output));
        CHECK_FALSE(session.BeginScope("{"));
        CHECK_FALSE(session.EndScope("}"));
        CHECK_FALSE(session.AddLine("x"));
        CHECK_FALSE(session.Finish());
        CHECK(session.GetError().m_result == error.m_result);
        return error;
    };

    CHECK(run(graph, emitters, NodeId{99}).m_result == GraphCompileResult::UnknownNode);
    CHECK(run(graph, Registry(Schema::Get()), output).m_result == GraphCompileResult::MissingImplementation);
    const GraphCompileError failed = run(graph, emitters, text);
    CHECK(failed.m_result == GraphCompileResult::NodeFailed);
    CHECK(failed.m_message == "no text here");
    CHECK(failed.m_node == text);
    CHECK(run(graph, emitters, single).m_result == GraphCompileResult::NodeFailed);
    CHECK(run(graph, emitters, settings).m_result == GraphCompileResult::PreludeConflict);
    CHECK(run(graph, emitters, lines).m_result == GraphCompileResult::NodeFailed);

    // An int that the language cannot convert. The one that it cannot write is in the next test.
    NodeGraph converted = graph;
    Schema::Connect(converted, integer, "Value", output, "Value");
    CHECK(run(converted, emitters, output).m_result == GraphCompileResult::UnsupportedConversion);
    // A required input that is not connected, asked for.
    Registry texture(Schema::Get());
    Register(texture, "Sample",
             [](NodeEmitContext& context)
             {
                 context.SetOutput(0, context.GetInput(0));
                 return true;
             });
    CHECK(run(graph, texture, sample).m_result == GraphCompileResult::MissingInput);

    // An output that is used and was not set.
    NodeGraph unset = graph;
    const NodeId source = Schema::Add(unset, "Texture");
    Schema::Connect(unset, source, "Texture", sample, "Texture");
    const GraphCompileError left = run(unset, emitters, sample);
    CHECK(left.m_result == GraphCompileResult::NodeFailed);
    CHECK(left.m_node == source);

    {
        GraphCodeSession session(graph, emitters, language);
        CHECK(session.BeginScope("{"));
        CHECK_FALSE(session.Finish());
        CHECK(session.GetError().m_result == GraphCompileResult::UnbalancedScope);
    }
    {
        GraphCodeSession session(graph, emitters, language);
        CHECK_FALSE(session.EndScope("}"));
        CHECK(session.GetError().m_result == GraphCompileResult::UnbalancedScope);
    }
}

TEST_CASE("GraphCodeSession: a constant that the language cannot write")
{
    NodeGraphSchema schema;
    schema.AddPinType({"Int", PinKind::Value, GraphValueType::Int});
    NodeType type;
    type.m_name = "Output.Int";
    type.m_inputs = {{"Value", PinTypeId::FromName("Int"), PinCapacity::Single, std::int64_t{-1}}};
    schema.AddNodeType(type);
    schema.Freeze();

    Registry emitters(schema);
    Register(emitters, "Output.Int",
             [](NodeEmitContext& context)
             {
                 context.AddLine(context.GetInput(0));
                 return true;
             });
    NodeGraph graph(schema);
    const NodeId node = graph.AddNode(*schema.FindNodeType("Output.Int"));
    const BraceTestLanguage language;
    GraphCodeSession session(graph, emitters, language);
    CHECK_FALSE(session.EmitNode(node));
    CHECK(session.GetError().m_result == GraphCompileResult::UnsupportedValue);
}

TEST_CASE("GraphCodeSession: names are valid and unique, and long expressions are stored")
{
    NodeGraphSchema schema;
    schema.AddPinType({"Float", PinKind::Value, GraphValueType::Float});
    const PinTypeId number = PinTypeId::FromName("Float");
    NodeType type;
    type.m_name = "Names";
    for (const char* const name : {"A b", "A_b", "2\xC3\xB1", "Short", "Long"})
    {
        type.m_outputs.push_back({name, number, PinCapacity::Multiple, {}});
    }
    schema.AddNodeType(type);
    schema.Freeze();

    Registry emitters(schema);
    Register(emitters, "Names",
             [](NodeEmitContext& context)
             {
                 context.SetOutput(0, "a");
                 context.SetOutput(1, "b");
                 context.SetOutput(2, "c");
                 context.SetOutputInline(3, std::string(GraphCodeSession::kMaxInlineLength, 'x'));
                 context.SetOutputInline(4, std::string(GraphCodeSession::kMaxInlineLength + 1, 'y'));
                 return true;
             });
    NodeGraph graph(schema);
    const NodeId node = graph.AddNode(*schema.FindNodeType("Names"));
    const BraceTestLanguage language;
    GraphCodeSession session(graph, emitters, language);
    REQUIRE(session.EmitNode(node));
    const std::optional<GeneratedCode> code = session.Finish();
    REQUIRE(code);
    CHECK(Join(code->m_body) == "let Float A_b_1 = a;\nlet Float A_b_1_1 = b;\nlet Float v2___1 = c;\n"
                                "let Float Long_1 = " +
                                    std::string(GraphCodeSession::kMaxInlineLength + 1, 'y') + ";\n");
}
