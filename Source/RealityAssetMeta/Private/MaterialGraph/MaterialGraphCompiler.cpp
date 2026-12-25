#include <RealityAssetMeta/MaterialGraph/MaterialGraphCompiler.h>

#include "MaterialGraphContext.h"
#include "MaterialGraphNames.h"

#include <RealityAssetMeta/MaterialGraph/HlslLanguage.h>
#include <RealityAssetMeta/MaterialGraph/MaterialGraphSource.h>
#include <RealityAssetMeta/MaterialGraph/MaterialNodeLibrary.h>
#include <RealityCore/Hash/Fnv1a64.h>
#include <RealityCore/Material/MaterialParameterCode.h>
#include <RealityCore/Material/MaterialShaderRegistry.h>
#include <RealityCore/NodeGraph/GraphCodeSession.h>
#include <RealityCore/NodeGraph/GraphTopology.h>
#include <RealityCore/NodeGraph/NodeType.h>

#include <algorithm>
#include <cmath>
#include <set>
#include <span>
#include <string>

namespace reality::assetmeta
{

namespace
{

using Diagnostic = MaterialGraphDiagnostic;

// Of a chain of multiplications that is followed for the rays: it bounds the recursion on a file that is not trusted.
constexpr int kMaxRayDepth = 16;

// What the rays multiply: at most one of each.
struct RayFactors
{
    std::string m_parameter{};
    std::string m_texture{};
    bool m_hasVertexColor = false;

    friend bool operator==(const RayFactors&, const RayFactors&) = default;
};

const std::string& NameOf(const core::GraphNode& node)
{
    return std::get<std::string>(node.m_properties[*node.m_type->FindProperty(MaterialNodeLibrary::kNameProperty)]);
}

// Whether what arrives to the input is a product of factors: their rgb, or with isAlpha their a.
bool CollectFactors(const core::NodeGraph& graph, core::NodeId node, std::uint32_t input, bool isAlpha, int depth,
                    RayFactors& factors)
{
    const std::span<const core::GraphConnection> incoming = graph.GetIncoming(node, input);
    if (incoming.empty() || depth > kMaxRayDepth)
    {
        return false;
    }
    const core::GraphNode& source = *graph.FindNode(incoming.front().m_fromNode);
    const std::string& type = source.m_type->m_name;
    const std::string& output = source.m_type->m_outputs[incoming.front().m_output].m_name;
    const bool isWholeColor = output == "RGBA" || output == "RGB";
    if (type.starts_with("Math.Multiply."))
    {
        const bool isWideEnough = isAlpha ? type.ends_with(".Float")
                                          : type.ends_with(".Float3") || type.ends_with(".Float4");
        return isWideEnough && CollectFactors(graph, source.m_id, 0, isAlpha, depth + 1, factors) &&
               CollectFactors(graph, source.m_id, 1, isAlpha, depth + 1, factors);
    }
    if (type == "Parameter.Float4")
    {
        if (output != (isAlpha ? "A" : "Value") || !factors.m_parameter.empty())
        {
            return false;
        }
        factors.m_parameter = NameOf(source);
        return true;
    }
    if (type == "Input.VertexColor")
    {
        if (!(isAlpha ? output == "A" : isWholeColor) || factors.m_hasVertexColor)
        {
            return false;
        }
        factors.m_hasVertexColor = true;
        return true;
    }
    // Texture.Sample with its UV unconnected.
    if (type != "Texture.Sample" || !(isAlpha ? output == "A" : isWholeColor) || !factors.m_texture.empty() ||
        !graph.GetIncoming(source.m_id, 1).empty())
    {
        return false;
    }
    const std::span<const core::GraphConnection> texture = graph.GetIncoming(source.m_id, 0);
    if (texture.empty())
    {
        return false;
    }
    factors.m_texture = NameOf(*graph.FindNode(texture.front().m_fromNode));
    return true;
}

bool FindRayColor(const core::NodeGraph& graph, const core::GraphNode& output, RayFactors& result)
{
    const std::optional<std::uint32_t> baseColor = output.m_type->FindInput("baseColor");
    const std::optional<std::uint32_t> opacity = output.m_type->FindInput(core::ShaderBaseDesc::kOpacityField);
    if (!baseColor || !opacity)
    {
        return false;
    }
    RayFactors color;
    RayFactors alpha;
    if (!CollectFactors(graph, output.m_id, *baseColor, false, 0, color) ||
        !CollectFactors(graph, output.m_id, *opacity, true, 0, alpha) || !(color == alpha))
    {
        return false;
    }
    result = std::move(color);
    return true;
}

std::string Hex(std::uint64_t value)
{
    constexpr std::string_view kDigits = "0123456789abcdef";
    std::string text(16, '0');
    for (std::size_t i = text.size(); i > 0; --i, value >>= 4)
    {
        text[i - 1] = kDigits[value & 0xF];
    }
    return text;
}

// The parameters and textures of the description, sorted by name.
core::MaterialShaderDesc Describe(const MaterialGraphSource& source)
{
    core::MaterialShaderDesc desc;
    for (const MaterialGraphParameter& parameter : source.m_parameters)
    {
        desc.m_parameters.push_back(parameter.m_desc);
    }
    for (const MaterialGraphTexture& texture : source.m_textures)
    {
        core::MaterialTextureDesc description;
        description.m_name = texture.m_source.m_name;
        description.m_usage = texture.m_usage;
        if (texture.m_usage == core::MaterialTextureUsage::Normal)
        {
            description.m_defaultValue = {0.5f, 0.5f, 1.0f, 1.0f};
        }
        description.m_metadata = texture.m_metadata;
        desc.m_textures.push_back(std::move(description));
    }
    const auto byName = [](const auto& a, const auto& b) { return a.m_name < b.m_name; };
    std::sort(desc.m_parameters.begin(), desc.m_parameters.end(), byName);
    std::sort(desc.m_textures.begin(), desc.m_textures.end(), byName);
    return desc;
}

// The first node that reads the name, or none.
core::NodeId FindReader(const core::NodeGraph& graph, const std::string& name)
{
    for (const core::GraphNode& node : graph.GetNodes())
    {
        if ((MaterialNodeLibrary::IsParameter(*node.m_type) || MaterialNodeLibrary::IsTexture(*node.m_type)) &&
            NameOf(node) == name)
        {
            return node.m_id;
        }
    }
    return {};
}

bool CheckNames(const MaterialGraphSource& source, std::vector<Diagnostic>& diagnostics)
{
    std::set<std::string> names;
    bool isValid = true;
    const auto check = [&](const std::string& name) {
        const bool isRepeated = !names.insert(name).second;
        if (isRepeated || !MaterialGraphNames::IsValid(name))
        {
            diagnostics.push_back({Diagnostic::Severity::Error, FindReader(source.m_content.m_graph, name),
                                   isRepeated ? "The name \"" + name + "\" is repeated"
                                              : "\"" + name + "\" is not a valid HLSL identifier"});
            isValid = false;
        }
    };
    for (const MaterialGraphParameter& parameter : source.m_parameters)
    {
        check(parameter.m_desc.m_name);
    }
    for (const MaterialGraphTexture& texture : source.m_textures)
    {
        check(texture.m_source.m_name);
    }
    return isValid;
}

// Appends a text, line by line, all written by one node.
void Append(CompiledMaterialGraph& result, std::string_view text, core::NodeId node = {})
{
    do
    {
        const std::size_t end = text.find('\n');
        result.m_hlsl.append(text.substr(0, end)).append("\n");
        result.m_lineNodes.push_back(node);
        text.remove_prefix(end == std::string_view::npos ? text.size() : end + 1);
    } while (!text.empty());
}

} // namespace

std::optional<CompiledMaterialGraph> MaterialGraphCompiler::Compile(const MaterialGraphSource& source,
                                                                    std::string_view name,
                                                                    const MaterialNodeLibrary& library,
                                                                    const core::MaterialShaderRegistry& shaders,
                                                                    std::vector<MaterialGraphDiagnostic>& diagnostics)
{
    const core::NodeGraph& graph = source.m_content.m_graph;
    const auto fail = [&diagnostics](core::NodeId node, std::string message) {
        diagnostics.push_back({Diagnostic::Severity::Error, node, std::move(message)});
        return std::nullopt;
    };

    std::vector<const core::GraphNode*> outputs;
    for (const core::GraphNode& node : graph.GetNodes())
    {
        if (MaterialNodeLibrary::GetShaderBase(*node.m_type))
        {
            outputs.push_back(&node);
        }
    }
    if (outputs.empty())
    {
        return fail({}, "The graph has no output node");
    }
    if (outputs.size() > 1)
    {
        for (const core::GraphNode* const node : outputs)
        {
            fail(node->m_id, "The graph has more than one output node");
        }
        return std::nullopt;
    }
    const core::GraphNode& output = *outputs.front();
    const core::ShaderBaseDesc* const base =
        shaders.FindShaderBase(*MaterialNodeLibrary::GetShaderBase(*output.m_type));
    if (base == nullptr)
    {
        return fail(output.m_id, "The shader base of the output node does not exist");
    }
    if (source.m_blendMode == core::MaterialBlendMode::Blend && !base->m_canBlend)
    {
        return fail(output.m_id, "The shader base " + base->m_name + " cannot blend");
    }
    if (!std::isfinite(source.m_alphaCutoff) || source.m_alphaCutoff < 0.0f)
    {
        return fail({}, "The alpha cutoff must be a number, not negative");
    }
    if (!CheckNames(source, diagnostics))
    {
        return std::nullopt;
    }

    const HlslLanguage language;
    MaterialGraphContext context{&source};
    core::GraphCodeSession session(graph, library.GetEmitters(), language, &context);
    session.EmitNode(output.m_id);
    const std::optional<core::GeneratedCode> code = session.Finish();
    if (!code)
    {
        return fail(session.GetError().m_node, session.GetError().m_message);
    }

    CompiledMaterialGraph result;
    result.m_shader = Describe(source);
    result.m_shader.m_name = name;
    result.m_shader.m_shaderBase = base->m_name;

    RayFactors rays;
    if (FindRayColor(graph, output, rays))
    {
        result.m_shader.m_rayColorFactor = rays.m_parameter;
        result.m_shader.m_rayColorTexture = rays.m_texture;
    }
    if (source.m_blendMode == core::MaterialBlendMode::Masked && result.m_shader.m_rayColorFactor.empty() &&
        result.m_shader.m_rayColorTexture.empty())
    {
        diagnostics.push_back({Diagnostic::Severity::Warning, output.m_id,
                               "Ray traced shadows will have no holes: base color and opacity are not the RGB and A "
                               "of one product of a parameter, the vertex color and a texture"});
    }

    std::set<std::string> read;
    for (const core::NodeId id : core::GraphTopology::SortUpstream(graph, std::span(&output.m_id, 1)))
    {
        const core::GraphNode& node = *graph.FindNode(id);
        if (MaterialNodeLibrary::IsParameter(*node.m_type) || MaterialNodeLibrary::IsTexture(*node.m_type))
        {
            read.insert(NameOf(node));
        }
    }
    for (const MaterialGraphParameter& parameter : source.m_parameters)
    {
        if (!read.contains(parameter.m_desc.m_name))
        {
            diagnostics.push_back(
                {Diagnostic::Severity::Warning, {}, "Nothing reads the parameter \"" + parameter.m_desc.m_name + "\""});
        }
    }

    Append(result, "// Generated by assetmeta::MaterialGraphCompiler. Do not edit.");
    Append(result, "#include \"" + base->m_include + "\"");
    Append(result, "");
    Append(result, core::MaterialParameterCode::Write(result.m_shader));
    Append(result, "");
    for (const core::GeneratedLine& line : code->m_prelude)
    {
        Append(result, line.m_text, line.m_node);
    }
    Append(result,
           "void EvaluateMaterial(MaterialInput input, MaterialParameters parameters, inout MaterialSurface surface)");
    Append(result, "{");
    for (const core::GeneratedLine& line : code->m_body)
    {
        Append(result, "    " + line.m_text, line.m_node);
    }
    Append(result, "}");
    Append(result, "");
    Append(result, "#include \"Material/SurfacePasses.hlsli\"");

    result.m_shader.m_shader = "Generated/" + Hex(core::Fnv1a64::Hash(result.m_hlsl));
    if (!shaders.IsValid(result.m_shader))
    {
        return fail({}, "The parameters or textures of the graph are not valid");
    }
    return result;
}

MaterialSource MaterialGraphCompiler::MakeMaterial(const MaterialGraphSource& source, std::string_view name)
{
    MaterialSource material;
    material.m_shader = name;
    material.m_blendMode = source.m_blendMode;
    material.m_twoSided = source.m_twoSided;
    if (source.m_blendMode == core::MaterialBlendMode::Masked)
    {
        material.m_alphaCutoff = source.m_alphaCutoff;
    }
    for (const MaterialGraphParameter& parameter : source.m_parameters)
    {
        material.m_parameters.push_back({parameter.m_desc.m_name, parameter.m_desc.m_defaultValue,
                                         static_cast<std::uint32_t>(parameter.m_desc.m_type)});
    }
    for (const MaterialGraphTexture& texture : source.m_textures)
    {
        if (!texture.m_source.m_path.empty())
        {
            material.m_textures.push_back(texture.m_source);
        }
    }
    return material;
}

} // namespace reality::assetmeta
