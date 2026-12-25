#include <RealityAssetMeta/Material/MaterialResolver.h>
#include <RealityAssetMeta/MaterialGraph/MaterialGraphCompiler.h>
#include <RealityAssetMeta/MaterialGraph/MaterialGraphEdits.h>
#include <RealityAssetMeta/MaterialGraph/MaterialGraphFile.h>
#include <RealityAssetMeta/MaterialGraph/MaterialNodeLibrary.h>
#include <RealityCore/Material/CoreMaterialShaders.h>
#include <RealityCore/Material/MaterialShaderRegistry.h>
#include <RealityCore/NodeGraph/NodeMetadata.h>
#include <RealityCore/NodeGraph/NodeType.h>
#include <RealityCore/Reflection/PropertyMetadata.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <ostream>
#include <string>
#include <vector>

using namespace reality;
using namespace reality::assetmeta;

namespace
{

struct Fixture
{
    core::MaterialShaderRegistry m_shaders{};
    const core::MaterialShaderRegistry& m_frozen = Register(m_shaders);
    MaterialNodeLibrary m_library{m_frozen};

    static const core::MaterialShaderRegistry& Register(core::MaterialShaderRegistry& shaders)
    {
        core::CoreMaterialShaders::Register(shaders);
        shaders.Freeze();
        return shaders;
    }

    core::NodeId Add(MaterialGraphSource& source, std::string_view type, std::string_view name = {}) const
    {
        core::NodeGraph& graph = source.m_content.m_graph;
        const core::NodeType* const found = m_library.GetSchema().FindNodeType(type);
        REQUIRE(found != nullptr);
        const core::NodeId node = graph.AddNode(*found);
        if (!name.empty())
        {
            graph.SetProperty(node, 0, std::string(name));
        }
        return node;
    }

    static void Connect(MaterialGraphSource& source, core::NodeId from, std::string_view output, core::NodeId to,
                        std::string_view input)
    {
        core::NodeGraph& graph = source.m_content.m_graph;
        const auto outputIndex = graph.FindNode(from)->m_type->FindOutput(output);
        const auto inputIndex = graph.FindNode(to)->m_type->FindInput(input);
        REQUIRE(outputIndex);
        REQUIRE(inputIndex);
        CHECK(graph.Connect({to, *inputIndex, from, *outputIndex}) == core::GraphEditResult::Success);
    }

    std::optional<CompiledMaterialGraph> Compile(const MaterialGraphSource& source,
                                                 std::vector<MaterialGraphDiagnostic>& diagnostics) const
    {
        diagnostics.clear();
        return MaterialGraphCompiler::Compile(source, "Materials/Brick.rmat", m_library, m_shaders, diagnostics);
    }

    // Parameter * sampled texture as base color and opacity, plus a normal map, math and a group.
    MaterialGraphSource MakeBrick() const
    {
        MaterialGraphSource source(m_library.GetSchema());
        MaterialGraphEdits::MakeDefault(source, "Core_PBR");
        const core::NodeId output{1};
        const core::NodeId tint{2};
        source.m_content.m_graph.Disconnect({output, *Input(source, output, "baseColor"), tint, 0});
        source.m_content.m_graph.Disconnect({output, *Input(source, output, "opacity"), tint, 4});
        CHECK(MaterialGraphEdits::AddTexture(source, "Textures/Brick.dds", core::MaterialTextureUsage::Color,
                                             {0.0f, 100.0f}) == "Brick");
        const core::NodeId sample{4};
        const core::NodeId color = Add(source, "Math.Multiply.Float3");
        const core::NodeId alpha = Add(source, "Math.Multiply.Float");
        Connect(source, sample, "RGB", color, "A");
        Connect(source, tint, "Value", color, "B");
        Connect(source, sample, "A", alpha, "A");
        Connect(source, tint, "A", alpha, "B");
        Connect(source, color, "Result", output, "baseColor");
        Connect(source, alpha, "Result", output, "opacity");

        MaterialGraphEdits::AddTexture(source, "Textures/Brick_n.dds", core::MaterialTextureUsage::Normal,
                                       {0.0f, 300.0f});
        const core::NodeId normal{8};
        Connect(source, normal, "Normal", output, "normal");
        const core::NodeId divide = Add(source, "Math.Divide.Float");
        source.m_content.m_graph.SetInputValue(divide, 1, -2.5f);
        Connect(source, divide, "Result", output, "roughness");
        source.m_blendMode = core::MaterialBlendMode::Masked;
        source.m_parameters.front().m_desc.m_metadata.emplace("Min", 0.0);
        source.m_content.m_annotations.m_comments.push_back({1, "Height \"goes\"\nin Alpha", {0.0f, -120.0f}, {240.0f, 80.0f}});
        return source;
    }

    static std::optional<std::uint32_t> Input(const MaterialGraphSource& source, core::NodeId node,
                                              std::string_view name)
    {
        return source.m_content.m_graph.FindNode(node)->m_type->FindInput(name);
    }
};

bool HasError(const std::vector<MaterialGraphDiagnostic>& diagnostics, core::NodeId node, std::string_view text)
{
    return std::any_of(diagnostics.begin(), diagnostics.end(), [&](const MaterialGraphDiagnostic& diagnostic) {
        return diagnostic.m_severity == MaterialGraphDiagnostic::Severity::Error && diagnostic.m_node == node &&
               diagnostic.m_message.find(text) != std::string::npos;
    });
}

} // namespace

TEST_CASE("Every material node has an emitter and its metadata")
{
    const Fixture fixture;
    CHECK(fixture.m_library.GetEmitters().GetMissing().empty());
    for (const core::NodeType* const type : fixture.m_library.GetSchema().GetNodeTypes())
    {
        CAPTURE(type->m_name);
        CHECK(type->m_metadata.contains(core::NodeMetadata::kDisplayName));
        CHECK(type->m_metadata.contains(core::NodeMetadata::kCategory));
        CHECK(type->m_metadata.contains(core::NodeMetadata::kTooltip));
        for (const auto* pins : {&type->m_inputs, &type->m_outputs})
        {
            for (const core::PinDesc& pin : *pins)
            {
                CHECK(pin.m_metadata.contains(core::NodeMetadata::kDisplayName));
                CHECK(pin.m_metadata.contains(core::NodeMetadata::kTooltip));
            }
        }
        for (const core::NodePropertyDesc& property : type->m_properties)
        {
            CHECK(property.m_metadata.contains(core::NodeMetadata::kTooltip));
        }
    }
}

TEST_CASE("A material graph gives the same text however it is laid out, and survives its file")
{
    const Fixture fixture;
    MaterialGraphSource source = fixture.MakeBrick();
    std::vector<MaterialGraphDiagnostic> diagnostics;
    const auto compiled = fixture.Compile(source, diagnostics);
    for (const MaterialGraphDiagnostic& diagnostic : diagnostics)
    {
        CAPTURE(diagnostic.m_message);
        CHECK(diagnostic.m_severity == MaterialGraphDiagnostic::Severity::Warning);
    }
    REQUIRE(compiled);
    CHECK(compiled->m_shader.m_rayColorFactor == "BaseColor");
    CHECK(compiled->m_shader.m_rayColorTexture == "Brick");
    CHECK(static_cast<std::size_t>(std::count(compiled->m_hlsl.begin(), compiled->m_hlsl.end(), '\n')) ==
          compiled->m_lineNodes.size());
    CHECK(compiled->m_hlsl.find("surface.metallic") == std::string::npos);
    MESSAGE(compiled->m_hlsl);

    const std::string text = MaterialGraphFile::Write(source);
    CAPTURE(text);
    std::vector<std::string> errors;
    const auto read = MaterialGraphFile::Read(text, fixture.m_library, errors);
    CAPTURE(errors);
    REQUIRE(read);
    CHECK(MaterialGraphFile::Write(*read) == text);
    CHECK(read->m_parameters == source.m_parameters);
    CHECK(read->m_textures == source.m_textures);
    CHECK(read->m_content.m_annotations == source.m_content.m_annotations);
    CHECK(fixture.Compile(*read, diagnostics)->m_hlsl == compiled->m_hlsl);

    source.m_content.m_graph.SetPosition(core::NodeId{2}, {-500.0f, 7.0f});
    const std::vector<core::NodeId> grouped{core::NodeId{2}, core::NodeId{4}};
    CHECK(source.m_content.m_annotations.AddGroup("Color", grouped) == 1);
    source.m_parameters.front().m_desc.m_defaultValue = {0.1f, 0.2f, 0.3f, 1.0f};
    CHECK(fixture.Compile(source, diagnostics)->m_hlsl == compiled->m_hlsl);
    CHECK(MaterialGraphFile::Read(MaterialGraphFile::Write(source), fixture.m_library, errors));

    const MaterialSource material = MaterialGraphCompiler::MakeMaterial(source, "Materials/Brick.rmat");
    const auto description = MaterialResolver::Resolve(
        material, std::nullopt, compiled->m_shader,
        [](std::string_view, core::MaterialTextureUsage) { return std::optional<core::AssetId>(core::AssetId{}); },
        errors);
    CAPTURE(errors);
    REQUIRE(description);
    CHECK(description->m_parameters.size() == 1);
    CHECK(description->m_textures.size() == 2);
}

TEST_CASE("A material graph that cannot be compiled names the node")
{
    const Fixture fixture;
    std::vector<MaterialGraphDiagnostic> diagnostics;
    MaterialGraphSource source(fixture.m_library.GetSchema());
    CHECK_FALSE(fixture.Compile(source, diagnostics));
    CHECK(HasError(diagnostics, {}, "no output"));

    const core::NodeId output = fixture.Add(source, "Output.Core_PBR");
    const core::NodeId parameter = fixture.Add(source, "Parameter.Float", "Missing");
    Fixture::Connect(source, parameter, "Value", output, "roughness");
    CHECK_FALSE(fixture.Compile(source, diagnostics));
    CHECK(HasError(diagnostics, parameter, "no parameter"));
    source.m_content.m_graph.RemoveNode(parameter);

    const core::NodeId sample = fixture.Add(source, "Texture.Sample");
    Fixture::Connect(source, sample, "R", output, "metallic");
    CHECK_FALSE(fixture.Compile(source, diagnostics));
    CHECK(HasError(diagnostics, sample, "not connected"));

    const core::NodeId second = fixture.Add(source, "Output.Core_PBR");
    CHECK_FALSE(fixture.Compile(source, diagnostics));
    CHECK(HasError(diagnostics, output, "more than one"));
    CHECK(HasError(diagnostics, second, "more than one"));
}

TEST_CASE("A damaged .rmatgraph is rejected")
{
    const Fixture fixture;
    const std::string good = MaterialGraphFile::Write(fixture.MakeBrick());
    const auto rejects = [&](const std::string& text) {
        std::vector<std::string> errors;
        CAPTURE(text);
        CHECK_FALSE(MaterialGraphFile::Read(text, fixture.m_library, errors));
        CHECK_FALSE(errors.empty());
    };
    const auto replaced = [&](std::string_view from, std::string_view to) {
        std::string text = good;
        const std::size_t at = text.find(from);
        REQUIRE(at != std::string::npos);
        return text.replace(at, from.size(), to);
    };
    rejects(good.substr(0, good.size() / 2));
    rejects(replaced("\"version\": 1", "\"version\": 2"));
    rejects(replaced("\"version\"", "\"extra\": 0, \"version\""));
    rejects(replaced("Math.Divide.Float", "Math.Unknown.Float"));
    rejects(replaced("\"output\": \"RGB\"", "\"output\": \"Nothing\""));

    // A cycle and a connection between a texture and a number.
    const std::string head = R"({"version": 1, "nextNodeId": 3, "nodes": [)"
                             R"({"id": 1, "type": "Math.Saturate.Float", "position": [0, 0]},)";
    rejects(head + R"({"id": 2, "type": "Math.Saturate.Float", "position": [0, 0]}], "connections": [)"
                   R"({"from": 1, "output": "Result", "to": 2, "input": "A"},)"
                   R"({"from": 2, "output": "Result", "to": 1, "input": "A"}]})");
    rejects(head + R"({"id": 2, "type": "Texture.Color", "position": [0, 0]}], "connections": [)"
                   R"({"from": 2, "output": "Texture", "to": 1, "input": "A"}]})");
}

TEST_CASE("The edits of a material graph keep nodes and lists together")
{
    const Fixture fixture;
    MaterialGraphSource source = fixture.MakeBrick();
    std::vector<MaterialGraphDiagnostic> diagnostics;
    CHECK(MaterialGraphEdits::MakeUniqueName(source, "base color") == "baseColor");
    CHECK(MaterialGraphEdits::MakeUniqueName(source, "Base Color") == "BaseColor2");
    CHECK_FALSE(MaterialGraphEdits::Rename(source, "BaseColor", "Brick"));
    CHECK_FALSE(MaterialGraphEdits::Rename(source, "BaseColor", "float3"));
    CHECK(MaterialGraphEdits::Rename(source, "BaseColor", "Tint"));
    CHECK(fixture.Compile(source, diagnostics));

    const core::NodeId constant = fixture.Add(source, "Constant.Float");
    Fixture::Connect(source, constant, "Value", core::NodeId{1}, "metallic");
    CHECK(MaterialGraphEdits::Promote(source, constant, "Metal") == "Metal");
    const auto compiled = fixture.Compile(source, diagnostics);
    REQUIRE(compiled);
    CHECK(compiled->m_hlsl.find("surface.metallic = parameters.Metal;") != std::string::npos);

    CHECK(MaterialGraphEdits::Remove(source, "Brick"));
    CHECK(source.m_textures.size() == 1);
    CHECK(MaterialGraphEdits::SetShaderBase(source, "Core_PBR"));
    CHECK_FALSE(MaterialGraphEdits::SetShaderBase(source, "Nothing"));
}

TEST_CASE("The new material nodes keep constants that are not exact binary fractions, and have their limits")
{
    const Fixture fixture;
    MaterialGraphSource source(fixture.m_library.GetSchema());
    MaterialGraphEdits::MakeDefault(source, "Core_PBR");
    const core::NodeId fresnel = fixture.Add(source, "Input.Fresnel");
    const core::NodeId saturation = fixture.Add(source, "Color.Saturation");
    source.m_content.m_graph.SetInputValue(fresnel, 0, 0.1f);
    source.m_content.m_graph.SetInputValue(saturation, 0, glm::vec3(0.6f, 0.2f, 0.1f));
    Fixture::Connect(source, fresnel, "Result", core::NodeId{1}, "roughness");
    Fixture::Connect(source, saturation, "Color", core::NodeId{1}, "emission");

    std::vector<std::string> errors;
    const std::string text = MaterialGraphFile::Write(source);
    const auto read = MaterialGraphFile::Read(text, fixture.m_library, errors);
    CAPTURE(errors);
    REQUIRE(read);
    CHECK(MaterialGraphFile::Write(*read) == text);

    for (const char* const name : {"Input.Fresnel", "Color.Saturation", "Color.Contrast", "Color.Blend.Multiply",
                                   "Texture.NormalStrength"})
    {
        CAPTURE(name);
        const core::NodeType* const type = fixture.m_library.GetSchema().FindNodeType(name);
        REQUIRE(type != nullptr);
        CHECK(std::any_of(type->m_inputs.begin(), type->m_inputs.end(), [](const core::PinDesc& pin) {
            return pin.m_metadata.contains(core::PropertyMetadata::kMin) &&
                   pin.m_metadata.contains(core::PropertyMetadata::kMax);
        }));
    }
}
