#include "MaterialValueNodes.h"

#include "MaterialGraphContext.h"
#include "MaterialNodeBuilder.h"

#include <RealityAssetMeta/MaterialGraph/HlslLanguage.h>
#include <RealityAssetMeta/MaterialGraph/MaterialGraphSource.h>
#include <RealityAssetMeta/MaterialGraph/MaterialNodeLibrary.h>
#include <RealityCore/NodeGraph/NodeEmitContext.h>
#include <RealityCore/NodeGraph/PinType.h>
#include <RealityCore/Reflection/PropertyMetadata.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>

namespace reality::assetmeta
{

namespace
{

using Builder = MaterialNodeBuilder;
using Library = MaterialNodeLibrary;

constexpr std::array<std::string_view, 4> kChannels{"R", "G", "B", "A"};
constexpr std::array<std::string_view, 4> kSwizzles{".r", ".g", ".b", ".a"};
constexpr std::string_view kWorldNormal = "SafeNormalize(input.normal) * (input.isFrontFace ? 1.0 : -1.0)";

// Value, and with four components also each channel: without them a graph could not use the alpha of a color.
void AddValueOutputs(core::NodeType& node, int count)
{
    node.m_outputs.push_back(Builder::MakeOutput("Value", Builder::GetTypeName(count), "The value."));
    for (std::size_t i = 0; count == 4 && i < kChannels.size(); ++i)
    {
        node.m_outputs.push_back(
            Builder::MakeOutput(std::string(kChannels[i]), Library::kFloat, "One channel of the value."));
    }
}

void SetValueOutputs(core::NodeEmitContext& context, const std::string& expression)
{
    context.SetOutputInline(0, expression);
    for (std::uint32_t i = 1; i < context.GetNode().m_type->m_outputs.size(); ++i)
    {
        context.SetOutputInline(i, expression + std::string(kSwizzles[i - 1]));
    }
}

void RegisterConstant(Builder& builder, std::string name, std::string_view displayName, std::string_view family,
                      std::string_view variant, int count, bool isColor)
{
    core::NodeType node = Builder::MakeNode(std::move(name), displayName, "Constant",
                                            "A value written in the shader: changing it compiles.", family, variant);
    node.m_properties.push_back(
        Builder::MakeProperty("Value", Builder::MakeValue(count, isColor ? 1.0f : 0.0f), "The constant."));
    if (isColor)
    {
        node.m_properties.back().m_metadata.emplace(core::PropertyMetadata::kColor, true);
    }
    AddValueOutputs(node, count);
    builder.Add(std::move(node), [count](core::NodeEmitContext& context) {
        const core::PinType type{std::string(Builder::GetTypeName(count)), core::PinKind::Value,
                                 core::GetGraphValueType(context.GetNode().m_properties[0])};
        const std::optional<std::string> literal =
            HlslLanguage().FormatLiteral(type, context.GetNode().m_properties[0]);
        if (!literal)
        {
            return context.Fail("The constant is not a finite number");
        }
        SetValueOutputs(context, *literal);
        return true;
    });
}

void RegisterParameter(Builder& builder, int count)
{
    const std::string_view type = Builder::GetTypeName(count);
    core::NodeType node = Builder::MakeNode("Parameter." + std::string(type), "Parameter", "Parameter",
                                            "A value that the instances of the material can change.", "Parameter",
                                            type);
    node.m_properties.push_back(Builder::MakeProperty(std::string(Library::kNameProperty), std::string(),
                                                      "Which parameter of the graph."));
    AddValueOutputs(node, count);
    builder.Add(std::move(node), [count](core::NodeEmitContext& context) {
        const std::string& name = context.GetPropertyAs<std::string>(0);
        const auto& parameters = context.GetUserData<MaterialGraphContext>()->m_source->m_parameters;
        const auto found = std::find_if(parameters.begin(), parameters.end(), [&name](const auto& parameter) {
            return parameter.m_desc.m_name == name;
        });
        if (found == parameters.end())
        {
            return context.Fail("There is no parameter \"" + name + "\"");
        }
        if (static_cast<int>(found->m_desc.m_type) != count)
        {
            return context.Fail("The parameter \"" + name + "\" is of another type");
        }
        SetValueOutputs(context, "parameters." + name);
        return true;
    });
}

void RegisterTexture(Builder& builder, std::string_view variant, std::string_view tooltip,
                     core::MaterialTextureUsage usage)
{
    const std::string_view type =
        usage == core::MaterialTextureUsage::Normal ? Library::kNormalTexture : Library::kTexture;
    core::NodeType node = Builder::MakeNode("Texture." + std::string(variant), std::string(variant) + " Texture",
                                            "Texture", tooltip);
    node.m_properties.push_back(Builder::MakeProperty(std::string(Library::kNameProperty), std::string(),
                                                      "Which texture of the graph."));
    node.m_outputs.push_back(Builder::MakeOutput("Texture", type, "The texture, for a sample node."));
    builder.Add(std::move(node), [usage](core::NodeEmitContext& context) {
        const std::string& name = context.GetPropertyAs<std::string>(0);
        const auto& textures = context.GetUserData<MaterialGraphContext>()->m_source->m_textures;
        const auto found = std::find_if(textures.begin(), textures.end(),
                                        [&name](const auto& texture) { return texture.m_source.m_name == name; });
        if (found == textures.end())
        {
            return context.Fail("There is no texture \"" + name + "\"");
        }
        if (found->m_usage != usage)
        {
            return context.Fail("The texture \"" + name + "\" has another use");
        }
        context.SetOutputInline(0, "parameters." + name);
        return true;
    });
}

// The coordinates of input.texCoords let the texture choose the set; connected ones replace both.
std::string GetCoordinates(core::NodeEmitContext& context)
{
    if (!context.IsConnected(1))
    {
        return "input.texCoords";
    }
    const std::string uv = context.GetInput(1);
    return "float4(" + uv + ", " + uv + ")";
}

core::PinDesc MakeCoordinates()
{
    return Builder::MakeInput("UV", Library::kFloat2, glm::vec2(0.0f),
                              "Coordinates. Unconnected: the set that the texture chooses.");
}

void RegisterSamplers(Builder& builder)
{
    core::NodeType sample =
        Builder::MakeNode("Texture.Sample", "Sample Texture", "Texture", "Reads a color or data texture.");
    sample.m_inputs.push_back(Builder::MakeInput("Texture", Library::kTexture, {}, "The texture to read."));
    sample.m_inputs.push_back(MakeCoordinates());
    sample.m_outputs.push_back(Builder::MakeOutput("RGBA", Library::kFloat4, "The four channels."));
    sample.m_outputs.push_back(Builder::MakeOutput("RGB", Library::kFloat3, "The color."));
    for (const std::string_view channel : kChannels)
    {
        sample.m_outputs.push_back(Builder::MakeOutput(std::string(channel), Library::kFloat, "One channel."));
    }
    builder.Add(std::move(sample), [](core::NodeEmitContext& context) {
        const std::string texture = context.GetInput(0);
        const std::string uv = GetCoordinates(context);
        const std::string name = "Sample_" + std::to_string(context.GetNode().m_id.m_value);
        context.AddLine("const float4 " + name + " = SampleMaterialTexture(" + texture + ", " + uv + ");");
        context.SetOutputInline(0, name);
        context.SetOutputInline(1, name + ".rgb");
        for (std::uint32_t i = 0; i < kSwizzles.size(); ++i)
        {
            context.SetOutputInline(2 + i, name + std::string(kSwizzles[i]));
        }
        return true;
    });

    core::NodeType normal = Builder::MakeNode("Texture.SampleNormal", "Sample Normal Map", "Texture",
                                              "Reads a normal map: X and Y from red and green, Z rebuilt.");
    normal.m_inputs.push_back(Builder::MakeInput("Texture", Library::kNormalTexture, {}, "The normal map to read."));
    normal.m_inputs.push_back(MakeCoordinates());
    normal.m_inputs.push_back(Builder::MakeInput("Strength", Library::kFloat, 1.0f, "Scales the X and Y."));
    normal.m_outputs.push_back(Builder::MakeOutput("Normal", Library::kFloat3, "Normal in tangent space."));
    builder.Add(std::move(normal), [](core::NodeEmitContext& context) {
        const std::string texture = context.GetInput(0);
        const std::string uv = GetCoordinates(context);
        const std::string strength = context.GetInput(2);
        const std::string xy = "NormalXY_" + std::to_string(context.GetNode().m_id.m_value);
        context.AddLine("const float2 " + xy + " = SampleMaterialTexture(" + texture + ", " + uv +
                        ").xy * 2.0 - 1.0;");
        context.SetOutput(0, "float3(" + xy + " * " + strength + ", sqrt(saturate(1.0 - dot(" + xy + ", " + xy +
                                 "))))");
        return true;
    });
}

void RegisterInputs(Builder& builder)
{
    core::NodeType texCoord =
        Builder::MakeNode("Input.TexCoord", "Texture Coordinates", "Input", "Texture coordinates of the mesh.");
    texCoord.m_properties.push_back(Builder::MakeProperty("Set", std::int64_t{0}, "Which set: 0 or 1."));
    texCoord.m_properties.back().m_metadata.emplace(core::PropertyMetadata::kMin, 0.0);
    texCoord.m_properties.back().m_metadata.emplace(core::PropertyMetadata::kMax, 1.0);
    texCoord.m_outputs.push_back(Builder::MakeOutput("UV", Library::kFloat2, "The coordinates."));
    builder.Add(std::move(texCoord), [](core::NodeEmitContext& context) {
        const std::int64_t set = context.GetPropertyAs<std::int64_t>(0);
        if (set != 0 && set != 1)
        {
            return context.Fail("The set of texture coordinates must be 0 or 1");
        }
        context.SetOutputInline(0, set == 0 ? "input.texCoords.xy" : "input.texCoords.zw");
        return true;
    });

    core::NodeType color =
        Builder::MakeNode("Input.VertexColor", "Vertex Color", "Input", "Color of the vertices, linear.");
    color.m_outputs.push_back(Builder::MakeOutput("RGBA", Library::kFloat4, "The four channels."));
    color.m_outputs.push_back(Builder::MakeOutput("RGB", Library::kFloat3, "The color."));
    for (const std::string_view channel : kChannels)
    {
        color.m_outputs.push_back(Builder::MakeOutput(std::string(channel), Library::kFloat, "One channel."));
    }
    builder.Add(std::move(color), [](core::NodeEmitContext& context) {
        context.SetOutputInline(0, "input.color");
        context.SetOutputInline(1, "input.color.rgb");
        for (std::uint32_t i = 0; i < kSwizzles.size(); ++i)
        {
            context.SetOutputInline(2 + i, "input.color" + std::string(kSwizzles[i]));
        }
        return true;
    });
}

// The geometry of the pixel. The normal is the one of the vertices, on the side that is seen.
void RegisterSurfaceInputs(Builder& builder)
{
    core::NodeType normal = Builder::MakeNode("Input.WorldNormal", "World Normal", "Input",
                                              "Normal of the vertices in world space, without the normal map.");
    normal.m_outputs.push_back(Builder::MakeOutput("Normal", Library::kFloat3, "Normalized."));
    builder.Add(std::move(normal), [](core::NodeEmitContext& context) {
        context.SetOutput(0, kWorldNormal);
        return true;
    });

    core::NodeType view = Builder::MakeNode("Input.ViewDirection", "View Direction", "Input",
                                            "Direction from the pixel to the camera, in world space.");
    view.m_outputs.push_back(Builder::MakeOutput("Direction", Library::kFloat3, "Normalized."));
    builder.Add(std::move(view), [](core::NodeEmitContext& context) {
        context.SetOutputInline(0, "input.view");
        return true;
    });

    // Source: Schlick, "An Inexpensive BRDF Model for Physically-based Rendering", 1994.
    core::NodeType fresnel = Builder::MakeNode("Input.Fresnel", "Fresnel", "Input",
                                               "Grows towards the silhouette: Schlick's approximation.");
    fresnel.m_inputs.push_back(
        Builder::MakeInput("Exponent", Library::kFloat, 5.0f, "How narrow the rim is. 5 is Schlick's."));
    Builder::SetRange(fresnel.m_inputs.back(), 0.0, 64.0);
    fresnel.m_inputs.push_back(Builder::MakeInput("BaseReflectivity", Library::kFloat, 0.04f,
                                                  "Value seen head on.", "Base Reflectivity"));
    Builder::SetRange(fresnel.m_inputs.back(), 0.0, 1.0);
    fresnel.m_outputs.push_back(Builder::MakeOutput("Result", Library::kFloat, "From the base to 1."));
    builder.Add(std::move(fresnel), [](core::NodeEmitContext& context) {
        const std::string exponent = context.GetInput(0);
        const std::string base = context.GetInput(1);
        context.SetOutput(0, "lerp(pow(max(1.0 - saturate(dot(" + std::string(kWorldNormal) +
                                 ", input.view)), 1e-6), max(" + exponent + ", 0.0)), 1.0, " + base + ")");
        return true;
    });

    core::NodeType pixel = Builder::MakeNode("Input.PixelPosition", "Pixel Position", "Input",
                                             "Position of the pixel on the render target, in pixels.");
    pixel.m_outputs.push_back(Builder::MakeOutput("XY", Library::kFloat2, "From the top left corner."));
    builder.Add(std::move(pixel), [](core::NodeEmitContext& context) {
        context.SetOutputInline(0, "input.fragment.xy");
        return true;
    });

    core::NodeType face = Builder::MakeNode("Input.IsFrontFace", "Is Front Face", "Input",
                                            "1 on the front face, 0 on the back face of a two-sided material.");
    face.m_outputs.push_back(Builder::MakeOutput("Result", Library::kFloat, "0 or 1."));
    builder.Add(std::move(face), [](core::NodeEmitContext& context) {
        context.SetOutput(0, "input.isFrontFace ? 1.0 : 0.0");
        return true;
    });
}

} // namespace

void MaterialValueNodes::Register(MaterialNodeBuilder& builder)
{
    for (int count = 1; count <= 4; ++count)
    {
        const std::string_view type = Builder::GetTypeName(count);
        RegisterConstant(builder, "Constant." + std::string(type), "Constant", "Constant", type, count, false);
        RegisterParameter(builder, count);
    }
    RegisterConstant(builder, "Constant.Color", "Color", {}, {}, 4, true);
    RegisterTexture(builder, "Color", "A public color texture (sRGB or HDR).", core::MaterialTextureUsage::Color);
    RegisterTexture(builder, "Data", "A public texture of linear data.", core::MaterialTextureUsage::Data);
    RegisterTexture(builder, "Normal", "A public normal map.", core::MaterialTextureUsage::Normal);
    RegisterSamplers(builder);
    RegisterInputs(builder);
    RegisterSurfaceInputs(builder);
}

} // namespace reality::assetmeta
