#include "MaterialVectorNodes.h"

#include "MaterialNodeBuilder.h"

#include <RealityAssetMeta/MaterialGraph/MaterialNodeLibrary.h>
#include <RealityCore/NodeGraph/NodeEmitContext.h>
#include <RealityCore/Reflection/PropertyMetadata.h>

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

constexpr std::array<std::string_view, 4> kAxes{"X", "Y", "Z", "W"};
constexpr std::array<std::string_view, 4> kSwizzles{".x", ".y", ".z", ".w"};

// Luminance of linear Rec. 709 primaries. Source: ITU-R BT.709.
constexpr std::string_view kLuminance = "float3(0.2126, 0.7152, 0.0722)";

std::string HlslType(int count)
{
    std::string type(Builder::GetTypeName(count));
    type[0] = 'f';
    return type;
}

// A zero vector stays zero instead of becoming NaN.
void AddNormalizePrelude(core::NodeEmitContext& context, int count)
{
    const std::string type = HlslType(count);
    context.AddPrelude("Normalize." + type, type + " MaterialGraphNormalize(" + type +
                                                " v)\n{\n    return v * rsqrt(max(dot(v, v), 1e-12));\n}\n");
}

core::NodeType MakeVariant(const std::string& family, std::string_view displayName, std::string_view category,
                           std::string_view tooltip, int count)
{
    const std::string_view type = Builder::GetTypeName(count);
    return Builder::MakeNode(family + "." + std::string(type), displayName, category, tooltip, family, type);
}

void AddColorInput(core::NodeType& node, std::string name, float value, std::string_view tooltip)
{
    node.m_inputs.push_back(Builder::MakeInput(std::move(name), Library::kFloat3, glm::vec3(value), tooltip));
    node.m_inputs.back().m_metadata.emplace(core::PropertyMetadata::kColor, true);
}

void AddNormalInput(core::NodeType& node, std::string name, std::string_view tooltip)
{
    node.m_inputs.push_back(
        Builder::MakeInput(std::move(name), Library::kFloat3, glm::vec3(0.0f, 0.0f, 1.0f), tooltip));
}

void RegisterCombineAndSplit(Builder& builder, int count)
{
    core::NodeType combine =
        MakeVariant("Vector.Combine", "Combine", "Vector", "Makes a vector from its components.", count);
    for (int i = 0; i < count; ++i)
    {
        combine.m_inputs.push_back(Builder::MakeInput(std::string(kAxes[static_cast<std::size_t>(i)]), Library::kFloat,
                                                      i == 3 ? 1.0f : 0.0f, "One component."));
    }
    combine.m_outputs.push_back(Builder::MakeOutput("Result", Builder::GetTypeName(count), "The vector."));
    builder.Add(std::move(combine), [count](core::NodeEmitContext& context) {
        std::string expression = HlslType(count) + "(";
        for (std::uint32_t i = 0; i < static_cast<std::uint32_t>(count); ++i)
        {
            expression += (i == 0 ? "" : ", ") + context.GetInput(i);
        }
        context.SetOutput(0, expression + ")");
        return true;
    });

    core::NodeType split =
        MakeVariant("Vector.Split", "Split", "Vector", "Takes a vector apart into its components.", count);
    split.m_inputs.push_back(
        Builder::MakeInput("A", Builder::GetTypeName(count), Builder::MakeValue(count, 0.0f), "The vector."));
    for (int i = 0; i < count; ++i)
    {
        split.m_outputs.push_back(Builder::MakeOutput(std::string(kAxes[static_cast<std::size_t>(i)]), Library::kFloat,
                                                      "One component."));
    }
    builder.Add(std::move(split), [](core::NodeEmitContext& context) {
        const std::string vector = context.GetInput(0);
        for (std::uint32_t i = 0; i < context.GetNode().m_type->m_outputs.size(); ++i)
        {
            context.SetOutputInline(i, vector + std::string(kSwizzles[i]));
        }
        return true;
    });
}

// One vector operation: $0 and $1 are the inputs.
struct Operation
{
    std::string_view m_name{};
    std::string_view m_tooltip{};
    std::string_view m_before{}; // The code is m_before, A, and with two inputs m_between and B; then m_after.
    std::string_view m_between{};
    std::string_view m_after{};
    int m_inputCount = 1;
    bool m_isScalar = false; // The result is a Float.
};

void RegisterOperations(Builder& builder, int count)
{
    const std::array operations{
        Operation{"Dot", "Dot product of A and B.", "dot(", ", ", ")", 2, true},
        Operation{"Normalize", "A with length 1. A zero vector stays zero.", "MaterialGraphNormalize(", "", ")", 1,
                  false},
        Operation{"Length", "Length of A.", "length(", "", ")", 1, true},
        Operation{"Distance", "Distance between A and B.", "distance(", ", ", ")", 2, true},
        Operation{"Reflect", "A reflected on the plane with that normal, which is normalized.", "reflect(",
                  ", MaterialGraphNormalize(", "))", 2, false},
    };
    for (const Operation& operation : operations)
    {
        const bool isReflect = operation.m_name == "Reflect";
        core::NodeType node = MakeVariant("Vector." + std::string(operation.m_name), operation.m_name, "Vector",
                                          operation.m_tooltip, count);
        node.m_inputs.push_back(
            Builder::MakeInput("A", Builder::GetTypeName(count), Builder::MakeValue(count, 0.0f), "First vector."));
        if (operation.m_inputCount == 2)
        {
            node.m_inputs.push_back(Builder::MakeInput(isReflect ? "Normal" : "B", Builder::GetTypeName(count),
                                                       Builder::MakeValue(count, isReflect ? 1.0f : 0.0f),
                                                       isReflect ? "Normal of the plane." : "Second vector."));
        }
        node.m_outputs.push_back(Builder::MakeOutput(
            "Result", operation.m_isScalar ? Library::kFloat : Builder::GetTypeName(count), "Result."));
        builder.Add(std::move(node), [operation, count](core::NodeEmitContext& context) {
            std::string expression = std::string(operation.m_before) + context.GetInput(0);
            if (operation.m_inputCount == 2)
            {
                expression += std::string(operation.m_between) + context.GetInput(1);
            }
            expression += operation.m_after;
            if (expression.find("MaterialGraphNormalize") != std::string::npos)
            {
                AddNormalizePrelude(context, count);
            }
            context.SetOutput(0, expression);
            return true;
        });
    }
}

void RegisterCross(Builder& builder)
{
    core::NodeType node = Builder::MakeNode("Vector.Cross", "Cross", "Vector", "Cross product of A and B.");
    node.m_inputs.push_back(
        Builder::MakeInput("A", Library::kFloat3, glm::vec3(1.0f, 0.0f, 0.0f), "First vector."));
    node.m_inputs.push_back(
        Builder::MakeInput("B", Library::kFloat3, glm::vec3(0.0f, 1.0f, 0.0f), "Second vector."));
    node.m_outputs.push_back(Builder::MakeOutput("Result", Library::kFloat3, "Perpendicular to both."));
    builder.Add(std::move(node), [](core::NodeEmitContext& context) {
        const std::string a = context.GetInput(0);
        context.SetOutput(0, "cross(" + a + ", " + context.GetInput(1) + ")");
        return true;
    });
}

// a: the base, b: the blend layer. Source: W3C, "Compositing and Blending Level 1"; soft light is Pegtop's.
struct BlendMode
{
    std::string_view m_name{};
    std::string_view m_code{};
};

constexpr std::array kBlendModes{
    BlendMode{"Multiply", "a * b"},
    BlendMode{"Screen", "1.0 - (1.0 - a) * (1.0 - b)"},
    BlendMode{"Overlay", "lerp(2.0 * a * b, 1.0 - 2.0 * (1.0 - a) * (1.0 - b), step(0.5, a))"},
    BlendMode{"SoftLight", "(1.0 - 2.0 * b) * a * a + 2.0 * b * a"},
    BlendMode{"Add", "a + b"},
    BlendMode{"Subtract", "a - b"},
    BlendMode{"Difference", "abs(a - b)"},
    BlendMode{"Darken", "min(a, b)"},
    BlendMode{"Lighten", "max(a, b)"},
};

void RegisterColor(Builder& builder)
{
    for (const BlendMode& mode : kBlendModes)
    {
        const std::string name(mode.m_name);
        core::NodeType node =
            Builder::MakeNode("Color.Blend." + name, "Blend (" + name + ")", "Color",
                              "Blends a layer over a base color. Change Variant picks the mode.", "Color.Blend", name);
        AddColorInput(node, "Base", 0.0f, "Color below.");
        AddColorInput(node, "Blend", 1.0f, "Color of the layer.");
        node.m_inputs.push_back(Builder::MakeInput("Opacity", Library::kFloat, 1.0f, "How much of the layer."));
        Builder::SetRange(node.m_inputs.back(), 0.0, 1.0);
        node.m_outputs.push_back(Builder::MakeOutput("Color", Library::kFloat3, "The blended color."));
        builder.Add(std::move(node), [mode](core::NodeEmitContext& context) {
            context.AddPrelude("Blend." + std::string(mode.m_name),
                               "float3 MaterialGraphBlend" + std::string(mode.m_name) +
                                   "(float3 a, float3 b, float opacity)\n{\n    return lerp(a, " +
                                   std::string(mode.m_code) + ", saturate(opacity));\n}\n");
            const std::string base = context.GetInput(0);
            const std::string layer = context.GetInput(1);
            const std::string opacity = context.GetInput(2);
            context.SetOutput(0, "MaterialGraphBlend" + std::string(mode.m_name) + "(" + base + ", " + layer + ", " +
                                     opacity + ")");
            return true;
        });
    }

    core::NodeType saturation = Builder::MakeNode("Color.Saturation", "Saturation", "Color",
                                                  "Moves a color away from or towards its gray.");
    AddColorInput(saturation, "Color", 1.0f, "The color.");
    saturation.m_inputs.push_back(
        Builder::MakeInput("Saturation", Library::kFloat, 1.0f, "0 is gray, 1 leaves it as it is."));
    Builder::SetRange(saturation.m_inputs.back(), 0.0, 10.0);
    saturation.m_outputs.push_back(Builder::MakeOutput("Color", Library::kFloat3, "The new color."));
    builder.Add(std::move(saturation), [](core::NodeEmitContext& context) {
        const std::string color = context.GetInput(0);
        const std::string amount = context.GetInput(1);
        context.SetOutput(0, "max(lerp(dot(" + color + ", " + std::string(kLuminance) + ").xxx, " + color + ", " +
                                 amount + "), 0.0)");
        return true;
    });

    core::NodeType contrast =
        Builder::MakeNode("Color.Contrast", "Contrast", "Color", "Scales a color around a pivot.");
    AddColorInput(contrast, "Color", 1.0f, "The color.");
    contrast.m_inputs.push_back(Builder::MakeInput("Contrast", Library::kFloat, 1.0f, "1 leaves it as it is."));
    Builder::SetRange(contrast.m_inputs.back(), 0.0, 10.0);
    contrast.m_inputs.push_back(
        Builder::MakeInput("Pivot", Library::kFloat, 0.18f, "Value that does not change: middle gray."));
    Builder::SetRange(contrast.m_inputs.back(), 0.0, 1.0);
    contrast.m_outputs.push_back(Builder::MakeOutput("Color", Library::kFloat3, "The new color."));
    builder.Add(std::move(contrast), [](core::NodeEmitContext& context) {
        const std::string color = context.GetInput(0);
        const std::string amount = context.GetInput(1);
        const std::string pivot = context.GetInput(2);
        context.SetOutput(0, "max((" + color + " - " + pivot + ") * " + amount + " + " + pivot + ", 0.0)");
        return true;
    });

    core::NodeType luminance =
        Builder::MakeNode("Color.Luminance", "Luminance", "Color", "Luminance of a linear color.");
    AddColorInput(luminance, "Color", 1.0f, "The color.");
    luminance.m_outputs.push_back(Builder::MakeOutput("Luminance", Library::kFloat, "Rec. 709."));
    builder.Add(std::move(luminance), [](core::NodeEmitContext& context) {
        context.SetOutput(0, "dot(" + context.GetInput(0) + ", " + std::string(kLuminance) + ")");
        return true;
    });
}

void RegisterTextureOperations(Builder& builder)
{
    core::NodeType strength = Builder::MakeNode("Texture.NormalStrength", "Normal Strength", "Texture",
                                                "Flattens or strengthens a tangent space normal.");
    AddNormalInput(strength, "Normal", "Normal in tangent space.");
    strength.m_inputs.push_back(Builder::MakeInput("Strength", Library::kFloat, 1.0f, "0 is flat."));
    Builder::SetRange(strength.m_inputs.back(), 0.0, 10.0);
    strength.m_outputs.push_back(Builder::MakeOutput("Normal", Library::kFloat3, "Normalized."));
    builder.Add(std::move(strength), [](core::NodeEmitContext& context) {
        const std::string normal = context.GetInput(0);
        const std::string amount = context.GetInput(1);
        AddNormalizePrelude(context, 3);
        context.SetOutput(0, "MaterialGraphNormalize(float3(" + normal + ".xy * " + amount + ", lerp(1.0, " + normal +
                                 ".z, saturate(" + amount + "))))");
        return true;
    });

    // Source: Barre-Brisebois and Hill, "Blending in Detail", 2012 (Reoriented Normal Mapping).
    core::NodeType blend = Builder::MakeNode("Texture.NormalBlend", "Normal Blend", "Texture",
                                             "Puts a detail normal on a base one (Reoriented Normal Mapping).");
    AddNormalInput(blend, "Base", "Normal below, in tangent space.");
    AddNormalInput(blend, "Detail", "Detail normal, in tangent space.");
    blend.m_outputs.push_back(Builder::MakeOutput("Normal", Library::kFloat3, "Normalized."));
    builder.Add(std::move(blend), [](core::NodeEmitContext& context) {
        const std::string base = context.GetInput(0);
        const std::string detail = context.GetInput(1);
        AddNormalizePrelude(context, 3);
        context.AddPrelude("NormalBlend", "float3 MaterialGraphNormalBlend(float3 base, float3 detail)\n{\n"
                                          "    const float3 t = base + float3(0.0, 0.0, 1.0);\n"
                                          "    const float3 u = detail * float3(-1.0, -1.0, 1.0);\n"
                                          "    return MaterialGraphNormalize(t * (dot(t, u) / max(t.z, 1e-6)) - u);\n"
                                          "}\n");
        context.SetOutput(0, "MaterialGraphNormalBlend(" + base + ", " + detail + ")");
        return true;
    });

    core::NodeType unpack = Builder::MakeNode("Texture.UnpackORM", "Unpack ORM", "Texture",
                                              "Splits an occlusion, roughness and metallic texture, as in glTF.");
    unpack.m_inputs.push_back(Builder::MakeInput("RGB", Library::kFloat3, glm::vec3(1.0f, 1.0f, 0.0f),
                                                 "Sample of the texture."));
    unpack.m_outputs.push_back(Builder::MakeOutput("Occlusion", Library::kFloat, "Red."));
    unpack.m_outputs.push_back(Builder::MakeOutput("Roughness", Library::kFloat, "Green."));
    unpack.m_outputs.push_back(Builder::MakeOutput("Metallic", Library::kFloat, "Blue."));
    builder.Add(std::move(unpack), [](core::NodeEmitContext& context) {
        const std::string rgb = context.GetInput(0);
        for (std::uint32_t i = 0; i < 3; ++i)
        {
            context.SetOutputInline(i, rgb + std::string(kSwizzles[i]));
        }
        return true;
    });
}

} // namespace

void MaterialVectorNodes::Register(MaterialNodeBuilder& builder)
{
    for (int count = 2; count <= 4; ++count)
    {
        RegisterCombineAndSplit(builder, count);
        RegisterOperations(builder, count);
    }
    RegisterCross(builder);
    RegisterColor(builder);
    RegisterTextureOperations(builder);
}

} // namespace reality::assetmeta
