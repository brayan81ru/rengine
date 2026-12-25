#include "CookFixture.h"
#include "TestImages.h"

#include <Material/GeneratedShaderCompiler.h>

#include <RealityAssetMeta/MaterialGraph/MaterialGraphCompiler.h>
#include <RealityAssetMeta/MaterialGraph/MaterialGraphEdits.h>
#include <RealityAssetMeta/MaterialGraph/MaterialGraphFile.h>
#include <RealityAssetMeta/MaterialGraph/MaterialNodeLibrary.h>
#include <RealityCore/Assets/AssetBuffer.h>
#include <RealityCore/Assets/AssetContainerWriter.h>
#include <RealityCore/Assets/MaterialView.h>
#include <RealityCore/Assets/PipelineSetView.h>
#include <RealityCore/CurveParams/CurveParamTypes.h>
#include <RealityCore/CurveParams/ParameterCurve.h>
#include <RealityCore/Formats/AssetFileHeader.h>
#include <RealityCore/Formats/AssetSectionRecord.h>
#include <RealityCore/Formats/MaterialFormat.h>
#include <RealityCore/Formats/MaterialSection.h>
#include <RealityCore/Material/CoreMaterialShaders.h>
#include <RealityCore/Material/MaterialShaderRegistry.h>
#include <RealityCore/NodeGraph/NodeType.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>
#include <RealityCore/Reflection/TypeRegistry.h>
#include <RealityCore/Serialization/ArchiveSerializer.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstring>
#include <ostream>
#include <string>
#include <vector>

using namespace reality;
using namespace reality::assetmeta;

namespace
{

struct Graphs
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
        const core::NodeType* const found = m_library.GetSchema().FindNodeType(type);
        REQUIRE(found != nullptr);
        const core::NodeId node = source.m_content.m_graph.AddNode(*found);
        if (!name.empty())
        {
            source.m_content.m_graph.SetProperty(node, 0, std::string(name));
        }
        return node;
    }

    static void Connect(MaterialGraphSource& source, core::NodeId from, std::uint32_t output, core::NodeId to,
                        std::string_view input)
    {
        core::NodeGraph& graph = source.m_content.m_graph;
        const auto index = graph.FindNode(to)->m_type->FindInput(input);
        REQUIRE(index);
        REQUIRE(graph.Connect({to, *index, from, output}) == core::GraphEditResult::Success);
    }

    // The textures of the graph, which need one of its names: MakeEveryNode has one of each.
    static bool IsTexture(std::string_view name)
    {
        return name == "Texture.Color" || name == "Texture.Data" || name == "Texture.Normal";
    }

    // A curve with a jump and both extrapolations that write code, so that it is compiled too.
    static void SetKeys(MaterialGraphSource& source, core::NodeId node)
    {
        const core::NodeType& type = *source.m_content.m_graph.FindNode(node)->m_type;
        if (type.m_name != "Curve.Sample.Float")
        {
            return;
        }
        core::ParameterCurve<float> curve;
        REQUIRE(curve.SetKeys({{0.0f, 0.0f, 0.0f, 0.0f, core::CurveInterpolation::Constant}, {1.0f, 1.0f}}));
        curve.SetExtrapolation(core::CurveExtrapolation::Repeat, core::CurveExtrapolation::Mirror);
        core::TypeRegistry types;
        core::CurveParamTypes::Register(types);
        types.Freeze();
        const auto stored = core::GraphObject::Store(core::ArchiveSerializer(types), curve);
        REQUIRE(stored);
        source.m_content.m_graph.SetProperty(node, 0, *stored);
    }

    // Every node of the library, with every numeric output added up into the roughness.
    MaterialGraphSource MakeEveryNode() const
    {
        MaterialGraphSource source(m_library.GetSchema());
        const char* const names[] = {"p1", "p2", "p3", "p4"};
        for (int i = 0; i < 4; ++i)
        {
            MaterialGraphParameter parameter;
            parameter.m_desc.m_name = names[i];
            parameter.m_desc.m_type = static_cast<core::MaterialParameterType>(i + 1);
            source.m_parameters.push_back(parameter);
        }
        const std::pair<const char*, core::MaterialTextureUsage> textures[] = {
            {"ColorMap", core::MaterialTextureUsage::Color},
            {"DataMap", core::MaterialTextureUsage::Data},
            {"NormalMap", core::MaterialTextureUsage::Normal}};
        for (const auto& [name, usage] : textures)
        {
            MaterialGraphTexture texture;
            texture.m_source.m_name = name;
            texture.m_usage = usage;
            source.m_textures.push_back(texture);
        }

        const core::NodeId output = Add(source, "Output.Core_PBR");
        const core::NodeId coordinates = Add(source, "Input.TexCoord");
        const core::NodeId color = Add(source, "Texture.Color", "ColorMap");
        const core::NodeId data = Add(source, "Texture.Data", "DataMap");
        const core::NodeId normal = Add(source, "Texture.Normal", "NormalMap");
        core::NodeId sum{};
        const auto gather = [&](core::NodeId node) {
            const core::NodeType& type = *source.m_content.m_graph.FindNode(node)->m_type;
            for (std::uint32_t i = 0; i < type.m_outputs.size(); ++i)
            {
                const core::PinTypeId pin = type.m_outputs[i].m_type;
                if (pin == core::PinTypeId::FromName("Texture") || pin == core::PinTypeId::FromName("NormalTexture"))
                {
                    continue;
                }
                const core::NodeId add = Add(source, "Math.Add.Float");
                if (sum != core::NodeId{})
                {
                    Connect(source, sum, 0, add, "A");
                }
                Connect(source, node, i, add, "B");
                sum = add;
            }
        };
        for (const core::NodeType* const type : m_library.GetSchema().GetNodeTypes())
        {
            const std::string& name = type->m_name;
            if (name.starts_with("Output."))
            {
                continue;
            }
            if (name.starts_with("Parameter."))
            {
                const int count = name == "Parameter.Float" ? 1 : name.back() - '0';
                gather(Add(source, name, names[count - 1]));
            }
            else if (name == "Texture.Sample" || name == "Texture.SampleNormal")
            {
                const bool isNormal = name == "Texture.SampleNormal";
                for (const bool hasCoordinates : {false, true})
                {
                    for (const core::NodeId texture : {isNormal ? normal : color, isNormal ? normal : data})
                    {
                        const core::NodeId sample = Add(source, name);
                        Connect(source, texture, 0, sample, "Texture");
                        if (hasCoordinates)
                        {
                            Connect(source, coordinates, 0, sample, "UV");
                        }
                        gather(sample);
                    }
                }
            }
            else if (!IsTexture(name))
            {
                const core::NodeId node = Add(source, name);
                SetKeys(source, node);
                gather(node);
                if (name == "UV.TilingOffset")
                {
                    const core::NodeId connected = Add(source, name);
                    Connect(source, coordinates, 0, connected, "UV");
                    gather(connected);
                }
            }
        }
        Connect(source, sum, 0, output, "roughness");
        return source;
    }

    std::optional<CompiledMaterialGraph> Compile(const MaterialGraphSource& source) const
    {
        std::vector<MaterialGraphDiagnostic> diagnostics;
        auto compiled = MaterialGraphCompiler::Compile(source, "Materials/Brick.rmat", m_library, m_shaders,
                                                       diagnostics);
        for (const MaterialGraphDiagnostic& diagnostic : diagnostics)
        {
            CAPTURE(diagnostic.m_message);
            CHECK(diagnostic.m_severity == MaterialGraphDiagnostic::Severity::Warning);
        }
        return compiled;
    }
};

cooker::ShaderTools Tools()
{
    cooker::ShaderTools tools;
    tools.compiler = core::Paths::FromUtf8(REALITY_DXC).value();
    tools.validator = core::Paths::FromUtf8(REALITY_SPIRV_VAL).value();
    tools.targetEnvironment = "vulkan1.3";
    tools.timeout = std::chrono::minutes(2);
    return tools;
}

std::filesystem::path EngineShaders()
{
    return core::Paths::FromUtf8(REALITY_SHADER_SOURCES).value();
}

std::string Messages(const std::vector<MaterialGraphDiagnostic>& diagnostics)
{
    std::string text;
    for (const MaterialGraphDiagnostic& diagnostic : diagnostics)
    {
        text += std::to_string(diagnostic.m_node.m_value) + ": " + diagnostic.m_message + "\n";
    }
    return text;
}

struct Section
{
    core::AssetSectionRecord m_record{};
    std::vector<std::byte> m_data{};
};

std::vector<Section> ReadSections(const std::vector<std::byte>& file)
{
    core::AssetFileHeader header;
    std::memcpy(&header, file.data(), sizeof(header));
    std::vector<Section> sections(header.m_sectionCount);
    for (std::size_t i = 0; i < sections.size(); ++i)
    {
        Section& section = sections[i];
        std::memcpy(&section.m_record, file.data() + sizeof(header) + i * sizeof(section.m_record),
                    sizeof(section.m_record));
        const auto begin = file.begin() + static_cast<std::ptrdiff_t>(section.m_record.m_offset);
        section.m_data.assign(begin, begin + static_cast<std::ptrdiff_t>(section.m_record.m_size));
    }
    return sections;
}

// With the hashes of the file right again: only the rules of the format reject it.
core::AssetReadResult Open(const std::vector<Section>& sections)
{
    core::AssetContainerWriter writer;
    for (const Section& section : sections)
    {
        writer.AddSection(section.m_record.m_type, section.m_record.m_index, section.m_record.m_stride,
                          section.m_record.m_flags, section.m_data);
    }
    const std::vector<std::byte> file = writer.Build(core::MaterialFormat::kMagic, core::MaterialFormat::kVersion);
    core::AssetBuffer buffer = core::AssetBuffer::Allocate(file.size());
    std::ranges::copy(file, buffer.GetBytes().begin());
    core::MaterialView view;
    return core::MaterialView::Open(buffer.GetBytes(), view);
}

} // namespace

TEST_CASE("Every material node compiles with DXC and passes spirv-val")
{
    const Graphs graphs;
    const auto compiled = graphs.Compile(graphs.MakeEveryNode());
    REQUIRE(compiled);
    const cooker::GeneratedShaderCompiler compiler(Tools(), EngineShaders(), {});
    std::vector<MaterialGraphDiagnostic> diagnostics;
    const auto program = compiler.Compile(*compiled, graphs.m_shaders, diagnostics);
    CAPTURE(compiled->m_hlsl);
    CAPTURE(Messages(diagnostics));
    CHECK(diagnostics.empty());
    REQUIRE(program);
    CHECK(program->m_entries.size() == 3);
}

TEST_CASE("A message of DXC names the node, and the cache of shaders follows the includes")
{
    const Graphs graphs;
    MaterialGraphSource source(graphs.m_library.GetSchema());
    MaterialGraphEdits::MakeDefault(source, "Core_PBR");
    const core::NodeId output{1};
    const core::NodeId divide = graphs.Add(source, "Math.Divide.Float");
    Graphs::Connect(source, divide, 0, output, "roughness");
    const auto compiled = graphs.Compile(source);
    REQUIRE(compiled);

    const ScopedTempDirectory directory;
    const std::filesystem::path shaders = directory.GetPath() / "Shaders";
    std::filesystem::copy(EngineShaders(), shaders, std::filesystem::copy_options::recursive);
    const std::filesystem::path cache = directory.GetPath() / "cache";
    std::vector<MaterialGraphDiagnostic> diagnostics;

    CompiledMaterialGraph broken = *compiled;
    // The last line of the node is in the body of EvaluateMaterial; the ones before are its prelude.
    const auto last = std::find(broken.m_lineNodes.rbegin(), broken.m_lineNodes.rend(), divide);
    REQUIRE(last != broken.m_lineNodes.rend());
    std::size_t at = 0;
    for (auto step = broken.m_lineNodes.begin(); step != last.base() - 1; ++step)
    {
        at = broken.m_hlsl.find('\n', at) + 1;
    }
    broken.m_hlsl.replace(at, broken.m_hlsl.find('\n', at) - at, "    undefinedThing;");
    const cooker::GeneratedShaderCompiler compiler(Tools(), shaders, cache);
    CHECK_FALSE(compiler.Compile(broken, graphs.m_shaders, diagnostics));
    CAPTURE(Messages(diagnostics));
    REQUIRE_FALSE(diagnostics.empty());
    CHECK(std::any_of(diagnostics.begin(), diagnostics.end(), [divide](const MaterialGraphDiagnostic& diagnostic) {
        return diagnostic.m_node == divide && diagnostic.m_message.find("undefinedThing") != std::string::npos;
    }));

    diagnostics.clear();
    const auto first = compiler.Compile(*compiled, graphs.m_shaders, diagnostics);
    REQUIRE(first);
    const cooker::GeneratedShaderCompiler uncached(Tools(), shaders, {});
    const auto plain = uncached.Compile(*compiled, graphs.m_shaders, diagnostics);
    REQUIRE(plain);
    CHECK(plain->m_entries == first->m_entries);

    // Without a validator nothing compiles: only the cache can answer.
    cooker::ShaderTools tools = Tools();
    tools.validator = directory.GetPath() / "missing";
    const cooker::GeneratedShaderCompiler again(tools, shaders, cache);
    const auto reused = again.Compile(*compiled, graphs.m_shaders, diagnostics);
    REQUIRE(reused);
    CHECK(reused->m_entries == first->m_entries);
    CHECK(reused->m_desc->m_shader == first->m_desc->m_shader);

    const std::filesystem::path include = shaders / "Material" / "Velocity.hlsli";
    const auto text = core::FileSystem::ReadText(include);
    REQUIRE(text);
    REQUIRE(core::FileSystem::WriteText(include, *text + "\n// Changed.\n"));
    CHECK_FALSE(again.Compile(*compiled, graphs.m_shaders, diagnostics));
}

TEST_CASE("A material graph is cooked with its program, and its instance without it")
{
    const Graphs graphs;
    MaterialGraphSource source(graphs.m_library.GetSchema());
    MaterialGraphEdits::MakeDefault(source, "Core_PBR");
    CHECK(MaterialGraphEdits::AddTexture(source, "Textures/Brick.dds", core::MaterialTextureUsage::Color,
                                         {0.0f, 100.0f}) == "Brick");
    Graphs::Connect(source, core::NodeId{4}, 2, core::NodeId{1}, "emission");

    CookFixture fixture;
    fixture.Write("Textures/Brick.png", TestImages::Png(TestImages::Gradient(8, 8), 8, 8, 4));
    fixture.Write("Materials/Brick.rmatgraph", MaterialGraphFile::Write(source));
    fixture.Write("Materials/Dark.rmatinst",
                  std::string_view(R"({"parent": "Materials/Brick.rmat",)"
                                   R"( "parameters": {"BaseColor": [0.1, 0.1, 0.1, 1.0]}})"));
    const bool isCooked = fixture.Cook();
    CAPTURE(fixture.GetErrors());
    REQUIRE(isCooked);
    const auto first = fixture.ReadOutput();

    fixture.GetOptions().shaderCacheDirectory = fixture.GetSource() / ".." / "shaders";
    REQUIRE(fixture.Cook());
    CHECK(fixture.ReadOutput() == first);
    REQUIRE(fixture.Cook());
    CHECK(fixture.ReadOutput() == first);

    const std::vector<std::byte>& master = first.at("Materials/Brick.rmat");
    core::AssetBuffer buffer = core::AssetBuffer::Allocate(master.size());
    std::ranges::copy(master, buffer.GetBytes().begin());
    core::MaterialView view;
    REQUIRE(core::MaterialView::Open(buffer.GetBytes(), view) == core::AssetReadResult::Success);
    CHECK(view.GetShader() == "Materials/Brick.rmat");
    CHECK(view.GetTextures().size() == 1);
    CHECK(view.GetProgramTextures().size() == 1);
    std::string error;
    const auto program = core::GeneratedMaterialShader::Read(view, graphs.m_shaders, error);
    CAPTURE(error);
    REQUIRE(program);
    CHECK(program->m_entries.size() == 3);
    CHECK(program->m_desc->m_shader ==
          core::GeneratedMaterialShader::MakePath(core::GeneratedMaterialShader::HashCode(program->m_entries)));

    const std::vector<std::byte>& instance = first.at("Materials/Dark.rmat");
    core::AssetBuffer other = core::AssetBuffer::Allocate(instance.size());
    std::ranges::copy(instance, other.GetBytes().begin());
    core::MaterialView child;
    REQUIRE(core::MaterialView::Open(other.GetBytes(), child) == core::AssetReadResult::Success);
    CHECK(child.GetShader() == "Materials/Brick.rmat");
    CHECK(child.IsInstance());
    CHECK_FALSE(child.HasProgram());

    const std::vector<std::byte>& set = first.at("Pipelines.rpipelines");
    core::AssetBuffer pipelines = core::AssetBuffer::Allocate(set.size());
    std::ranges::copy(set, pipelines.GetBytes().begin());
    core::PipelineSetView programs;
    REQUIRE(core::PipelineSetView::Open(pipelines.GetBytes(), programs) == core::AssetReadResult::Success);
    REQUIRE(programs.GetPrograms().size() == 1);
    CHECK(programs.GetString(programs.GetPrograms()[0].m_shader) == "Materials/Brick.rmat");

    // Each section of the program, damaged.
    const std::vector<Section> sections = ReadSections(master);
    CHECK(Open(sections) == core::AssetReadResult::Success);
    int damaged = 0;
    for (std::size_t i = 0; i < sections.size(); ++i)
    {
        const auto type = static_cast<core::MaterialSection>(sections[i].m_record.m_type);
        if (type < core::MaterialSection::Program)
        {
            continue;
        }
        ++damaged;
        CAPTURE(sections[i].m_record.m_type);
        std::vector<Section> changed = sections;
        // The last byte: the padding of Program, the default of a texture, a size of an entry, the code.
        const bool isFloat = type == core::MaterialSection::ProgramTextures;
        std::vector<std::byte>& data = changed[i].m_data;
        data.back() = isFloat ? std::byte{0x7F} : data.back() ^ std::byte{0x40};
        if (isFloat)
        {
            data[data.size() - 2] = std::byte{0xC0}; // A NaN.
        }
        CHECK(Open(changed) != core::AssetReadResult::Success);
        if (type != core::MaterialSection::ProgramTextures)
        {
            changed = sections;
            changed.erase(changed.begin() + static_cast<std::ptrdiff_t>(i));
            CHECK(Open(changed) != core::AssetReadResult::Success);
        }
    }
    CHECK(damaged == 4);
}
