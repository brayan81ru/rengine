#include "MaterialProject.h"

#include <RealityAssetMeta/MaterialGraph/CompiledMaterialGraph.h>
#include <RealityAssetMeta/MaterialGraph/MaterialGraphEdits.h>
#include <RealityAssetMeta/MaterialGraph/MaterialGraphSource.h>
#include <RealityAssetMeta/MaterialGraph/MaterialNodeLibrary.h>
#include <RealityCore/CurveParams/ParameterCurve.h>
#include <RealityCore/Material/CoreMaterialShaders.h>
#include <RealityCore/Material/MaterialShaderRegistry.h>
#include <RealityCore/NodeGraph/NodeType.h>
#include <RealityCore/Reflection/PropertyMetadata.h>
#include <RealityCore/Threading/ThreadPool.h>
#include <RealityEditor/Assets/AssetAuthoring.h>
#include <RealityEditor/Material/MaterialDocument.h>
#include <RealityEditor/NodeGraph/GraphGeometry.h>
#include <RealityEditor/MaterialGraph/GraphShaderJob.h>
#include <RealityEditor/NodeGraph/GraphFragment.h>
#include <RealityEditor/NodeGraph/NodeGraphOperations.h>
#include <RealityEditor/MaterialGraph/MaterialGraphDocument.h>
#include <RealityEditor/Properties/PropertyAddress.h>
#include <RealityEditor/Properties/PropertyHandle.h>

#include <algorithm>
#include <thread>

using namespace reality;
using namespace reality::editor;
using assetmeta::MaterialGraphEdits;
using assetmeta::MaterialGraphSource;

namespace
{

struct GraphProject
{
    GraphProject()
    {
        core::CoreMaterialShaders::Register(shaders);
        shaders.Freeze();
        library.emplace(shaders);
        CHECK(AssetAuthoring::CreateMaterialGraph(project.CatalogDesc(), "Materials", "Graph").empty());
        catalog.Refresh();
        catalog.Wait();
    }

    std::unique_ptr<MaterialGraphDocument> Open()
    {
        std::vector<std::string> errors;
        auto document = MaterialGraphDocument::Open(FindAsset(catalog, "Materials/Graph.rmat"), catalog, *library,
                                                    shaders, errors);
        REQUIRE(document != nullptr);
        return document;
    }

    GraphShaderJob::Result Compile(MaterialGraphDocument& document)
    {
        GraphShaderJobDesc desc;
        desc.m_cooker = *core::Paths::FromUtf8(REALITY_COOKER_EXECUTABLE);
        desc.m_workDirectory = project.directory.GetPath() / "Work";
        desc.m_cacheDirectory = project.directory.GetPath() / "ShaderCache";
        desc.m_shaders = &shaders;
        desc.m_timeout = std::chrono::minutes(2);
        GraphShaderJob job(std::move(desc));
        const std::uint64_t request = job.Request(document.GetText(), document.GetMaterialPath());
        std::optional<GraphShaderJob::Result> result;
        while (!(result = job.Update()))
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        CHECK(result->m_request == request);
        return std::move(*result);
    }

    MaterialProject project{};
    core::ThreadPool workers{1};
    core::MaterialShaderRegistry shaders{};
    std::optional<assetmeta::MaterialNodeLibrary> library{};
    AssetCatalog catalog{project.CatalogDesc(), workers};
};

template <class T>
void Set(MaterialGraphDocument& document, const char* component, const std::string& path, const T& value)
{
    const PropertyHandle property(document.GetProperties(), {PropertyObject{}}, {component, path});
    PropertyValue next = document.GetProperties().Read({}, property.GetAddress());
    REQUIRE(next.template Get<T>() != nullptr);
    *next.template Get<T>() = value;
    CHECK(document.GetSession().SetOnce(property, next) == PropertyWriteResult::Success);
}

core::NodeId AddNode(MaterialGraphDocument& document, const char* type)
{
    core::NodeId added{};
    CHECK(document.Edit("Add", [&](MaterialGraphSource& source) {
        added = source.m_content.m_graph.AddNode(*document.GetLibrary().GetSchema().FindNodeType(type));
        return static_cast<bool>(added);
    }));
    return added;
}

void Connect(MaterialGraphDocument& document, core::NodeId from, const char* output, core::NodeId to,
             const char* input)
{
    CHECK(document.Edit("Connect", [&](MaterialGraphSource& source) {
        core::NodeGraph& graph = source.m_content.m_graph;
        const core::GraphConnection connection{to, graph.FindNode(to)->m_type->FindInput(input).value(), from,
                                               graph.FindNode(from)->m_type->FindOutput(output).value()};
        for (const core::GraphConnection& old : std::vector(graph.GetConnections().begin(), graph.GetConnections().end()))
        {
            if (old.m_toNode == connection.m_toNode && old.m_input == connection.m_input)
            {
                static_cast<void>(graph.Disconnect(old));
            }
        }
        return graph.Connect(connection) == core::GraphEditResult::Success;
    }));
}

} // namespace

TEST_CASE("Material graph editor: a texture times a color compiles, saves, cooks and is undone")
{
    GraphProject graph;
    const auto document = graph.Open();
    const std::string initial = document->GetText();
    REQUIRE(document->GetCompiled());
    const std::string before = document->GetCompiled()->m_shader.m_shader;

    // New nodes of a parameter and of a texture get an entry of their own.
    const core::NodeId texture = AddNode(*document, "Texture.Color");
    const core::NodeId sample = AddNode(*document, "Texture.Sample");
    const core::NodeId color = AddNode(*document, "Parameter.Float3");
    const core::NodeId multiply = AddNode(*document, "Math.Multiply.Float3");
    REQUIRE(document->GetSource().m_textures.size() == 1);
    CHECK(document->GetSubtitle(texture) == document->GetSource().m_textures.front().m_source.m_name);
    CHECK_FALSE(document->GetSubtitle(color).empty());

    Connect(*document, texture, "Texture", sample, "Texture");
    Connect(*document, sample, "RGB", multiply, "A");
    Connect(*document, color, "Value", multiply, "B");
    Connect(*document, multiply, "Result", core::NodeId{1}, "baseColor");

    // The image of the texture, as its field does it.
    Set(*document, "Textures", document->GetSubtitle(texture), core::AssetId::FromPath("Textures/Checker.dds"));
    CHECK(document->GetSource().m_textures.front().m_source.m_path == "Textures/Checker.dds");

    REQUIRE(document->GetCompiled());
    CHECK(document->GetDiagnostics().empty());
    const std::string code = document->GetCompiled()->m_shader.m_shader;
    CHECK(code != before);

    // A value is not code.
    Set(*document, "Parameters", document->GetSubtitle(color), glm::vec3(0.25f, 0.5f, 0.75f));
    REQUIRE(document->GetCompiled());
    CHECK(document->GetCompiled()->m_shader.m_shader == code);

    // What the preview compiles is what is cooked after saving.
    const GraphShaderJob::Result result = graph.Compile(*document);
    REQUIRE(result.m_shader);
    std::string error;
    REQUIRE(document->Save(error));
    CHECK_FALSE(document->IsModified());
    graph.project.Cook();

    const std::string saved = document->GetText();
    while (document->GetHistory().Undo())
    {
    }
    CHECK(document->GetText() == initial);
    while (document->GetHistory().Redo())
    {
    }
    CHECK(document->GetText() == saved);
    CHECK(graph.Open()->GetText() == saved);
}

TEST_CASE("Material graph editor: an error tells its node")
{
    GraphProject graph;
    const auto document = graph.Open();
    const core::NodeId sample = AddNode(*document, "Texture.Sample");
    Connect(*document, sample, "R", core::NodeId{1}, "roughness");

    CHECK_FALSE(document->GetCompiled());
    REQUIRE_FALSE(document->GetDiagnostics().empty());
    CHECK(document->GetDiagnostics().front().m_node == sample);
    const GraphShaderJob::Result result = graph.Compile(*document);
    CHECK_FALSE(result.m_shader);
    REQUIRE_FALSE(result.m_diagnostics.empty());
    CHECK(result.m_diagnostics.front().m_node == sample);
}

TEST_CASE("Material graph editor: nodes pasted in another graph bring what they read, not the output")
{
    GraphProject graph;
    const auto source = graph.Open();
    const auto target = graph.Open();
    const core::NodeId color = AddNode(*source, "Parameter.Float3");
    const core::NodeId multiply = AddNode(*source, "Math.Multiply.Float3");
    Set(*source, "Parameters", source->GetSubtitle(color), glm::vec3(0.25f, 0.5f, 0.75f));
    Connect(*source, color, "Value", multiply, "A");
    Connect(*source, multiply, "Result", core::NodeId{1}, "baseColor");

    const std::vector<core::NodeId> nodes{core::NodeId{1}, color, multiply};
    const GraphFragment fragment = NodeGraphOperations::Copy(*source, nodes);
    CHECK(fragment.m_nodes.size() == 2); // Not the output.
    CHECK(fragment.m_connections.size() == 1);
    const std::string before = target->GetText();
    const std::size_t listed = target->GetSource().m_parameters.size();
    REQUIRE(NodeGraphOperations::Paste(*target, fragment, {0.0f, 400.0f}).size() == 2);
    REQUIRE(target->GetSource().m_parameters.size() == listed + 1);
    CHECK(target->GetSource().m_parameters.back().m_desc.m_name == source->GetSubtitle(color));
    CHECK(target->GetSource().m_parameters.back().m_desc.m_type == core::MaterialParameterType::Float3);
    CHECK(target->GetSource().m_parameters.back().m_desc.m_defaultValue[2] == 0.75f);
    CHECK(target->GetCompiled());
    REQUIRE(target->GetHistory().Undo());
    CHECK(target->GetText() == before);
}

TEST_CASE("Material graph editor: the metadata, order and limits of a parameter are edited with undo and reach an instance")
{
    GraphProject graph;
    const auto document = graph.Open();
    const core::NodeId constant = AddNode(*document, "Constant.Float");
    Connect(*document, constant, "Value", core::NodeId{1}, "roughness");
    const std::string initial = document->GetText();
    REQUIRE(document->Edit("Convert to Parameter", [&](MaterialGraphSource& source) {
        return !MaterialGraphEdits::Promote(source, constant, "Wear").empty();
    }));
    REQUIRE(document->Edit("Reorder", [](MaterialGraphSource& source) {
        return MaterialGraphEdits::Move(source, "Wear", 0);
    }));

    Set(*document, "Parameters", "Wear.DisplayName", std::string("Amount of Wear"));
    Set(*document, "Parameters", "Wear.Tooltip", std::string("How worn it is."));
    Set(*document, "Parameters", "Wear.Category", std::string("Surface"));
    Set(*document, "Parameters", "Wear.Unit", std::string("mm"));
    Set(*document, "Parameters", "Wear.HasRange", true);
    Set(*document, "Parameters", "Wear.Max", 4.0f);
    Set(*document, "Parameters", "Wear.Min", -1.0f);
    const std::string edited = document->GetText();
    // Taking the limits away is undone with those that there were.
    Set(*document, "Parameters", "Wear.HasRange", false);
    CHECK(document->GetProperties().GetFields("Wear").size() == 6);
    REQUIRE(document->GetHistory().Undo());
    CHECK(document->GetText() == edited);
    while (document->GetHistory().Undo())
    {
    }
    while (document->GetHistory().Redo())
    {
    }
    REQUIRE(document->GetHistory().Undo());
    CHECK(document->GetText() == edited);

    // An instance shows them, in the order of the graph, and changes the value without code.
    std::string error;
    REQUIRE(document->Save(error));
    graph.project.Write("Materials/Worn.rmatinst", R"({ "parent": "Materials/Graph.rmat" })");
    graph.project.Cook();
    graph.catalog.Refresh();
    graph.catalog.Wait();
    std::vector<std::string> errors;
    const auto instance = MaterialDocument::Open(FindAsset(graph.catalog, "Materials/Worn.rmat"), graph.catalog,
                                                 graph.shaders, errors, &*graph.library);
    REQUIRE(instance != nullptr);
    MaterialPropertySource& properties = instance->GetProperties();
    const std::vector<PropertyAddress> parameters = properties.GetParameters();
    REQUIRE(parameters.size() == 2);
    CHECK(parameters.front().m_path == "Wear");
    const PropertyDescription description = properties.Describe(parameters.front());
    REQUIRE(description);
    const core::Metadata& metadata = *description.m_metadata;
    CHECK(std::get<std::string>(metadata.find(core::PropertyMetadata::kDisplayName)->second) == "Amount of Wear");
    CHECK(std::get<std::string>(metadata.find(core::PropertyMetadata::kTooltip)->second) == "How worn it is.");
    CHECK(std::get<double>(metadata.find(core::PropertyMetadata::kMax)->second) == 4.0);

    const PropertyHandle wear(properties, {PropertyObject{}}, {"Parameters", "Wear"});
    instance->GetSession().Finish();
    properties.SetOverridden({}, wear.GetAddress(), true);
    PropertyValue value = properties.Read({}, wear.GetAddress());
    REQUIRE(value.Get<float>() != nullptr);
    *value.Get<float>() = 2.0f;
    CHECK(instance->GetSession().SetOnce(wear, value) == PropertyWriteResult::Success);
    CHECK(instance->GetDescription());
    CHECK(instance->GetErrors().empty());
    CHECK(instance->Save(error));
    graph.project.Cook();
}

TEST_CASE("Material graph editor: auto layout does not overlap, is one step and keeps the code")
{
    GraphProject graph;
    const auto document = graph.Open();
    const core::NodeId a = AddNode(*document, "Constant.Float3");
    const core::NodeId b = AddNode(*document, "Constant.Float3");
    const core::NodeId sum = AddNode(*document, "Math.Add.Float3");
    AddNode(*document, "Texture.Sample");
    Connect(*document, a, "Value", sum, "A");
    Connect(*document, b, "Value", sum, "B");
    Connect(*document, sum, "Result", core::NodeId{1}, "emission");
    REQUIRE(NodeGraphOperations::Group(*document, "Sum", std::vector{a, b, sum}) != 0);
    CHECK(NodeGraphOperations::AddComment(*document, {0.0f, -200.0f}) != 0);
    const std::string before = document->GetText();
    const auto compiled = document->GetCompiled();

    REQUIRE(NodeGraphOperations::Arrange(*document));
    GraphGeometry geometry;
    geometry.Build(document->GetContent(), {});
    for (const GraphGeometry::Node& one : geometry.GetNodes())
    {
        for (const GraphGeometry::Node& other : geometry.GetNodes())
        {
            CHECK((one.m_node == other.m_node || !one.m_rect.Intersects(other.m_rect)));
        }
    }
    CHECK_FALSE(NodeGraphOperations::Arrange(*document)); // Already there.
    REQUIRE(document->GetCompiled().has_value() == compiled.has_value());
    if (compiled)
    {
        CHECK(document->GetCompiled()->m_hlsl == compiled->m_hlsl);
    }
    REQUIRE(document->GetHistory().Undo());
    CHECK(document->GetText() == before);

    CHECK(NodeGraphOperations::SetGroupName(*document, 1, "Total"));
    CHECK(NodeGraphOperations::SetCommentText(*document, 1, "Two\nlines"));
    CHECK(document->GetContent().m_annotations.m_comments.front().m_text == "Two\nlines");
    REQUIRE(document->GetHistory().Undo());
    REQUIRE(document->GetHistory().Undo());
    CHECK(document->GetText() == before);
}

TEST_CASE("Material graph editor: a curve and a limited input of the new nodes are edited, compiled, undone and redone")
{
    GraphProject graph;
    const auto document = graph.Open();
    const core::NodeId sample = AddNode(*document, "Curve.Sample.Float");
    const core::NodeId saturation = AddNode(*document, "Color.Saturation");
    Connect(*document, sample, "Value", core::NodeId{1}, "roughness");
    Connect(*document, saturation, "Color", core::NodeId{1}, "emission");
    REQUIRE(document->GetCompiled());
    const std::string before = document->GetCompiled()->m_shader.m_shader;
    const std::string initial = document->GetText();

    NodePropertySource& properties = document->GetNodeProperties();
    const PropertyHandle curve(properties, {PropertyObject{sample.m_value}},
                               {"Curve.Sample.Float", "Property.Curve"});
    PropertyValue value = curve.Read().m_value;
    REQUIRE(value.Get<core::ParameterCurve<float>>() != nullptr);
    CHECK(value.Get<core::ParameterCurve<float>>()->SetKeys({{0.0f, 0.2f}, {1.0f, 0.9f}}));
    CHECK(document->GetSession().SetOnce(curve, value) == PropertyWriteResult::Success);
    REQUIRE(document->GetCompiled());
    CHECK(document->GetCompiled()->m_shader.m_shader != before);
    CHECK(document->GetCompiled()->m_hlsl.find("Texels[") != std::string::npos);

    const PropertyDescription limits = properties.Describe({"Color.Saturation", "Input.Saturation"});
    REQUIRE(limits);
    CHECK(limits.m_metadata->contains(core::PropertyMetadata::kMin));
    CHECK(limits.m_metadata->contains(core::PropertyMetadata::kMax));

    const GraphShaderJob::Result result = graph.Compile(*document);
    CHECK(result.m_shader);
    const std::string edited = document->GetText();
    REQUIRE(document->GetHistory().Undo());
    CHECK(document->GetText() == initial);
    REQUIRE(document->GetHistory().Redo());
    CHECK(document->GetText() == edited);
    CHECK(graph.Open()->GetText() != edited); // Nothing was saved.
}
