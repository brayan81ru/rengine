#include "MaterialCurveNodes.h"

#include "MaterialNodeBuilder.h"

#include <RealityAssetMeta/MaterialGraph/MaterialNodeLibrary.h>
#include <RealityCore/CurveParams/ColorGradient.h>
#include <RealityCore/CurveParams/CurveLut.h>
#include <RealityCore/CurveParams/CurveParamTypes.h>
#include <RealityCore/CurveParams/ParameterCurve.h>
#include <RealityCore/NodeGraph/CodeNumber.h>
#include <RealityCore/NodeGraph/GraphObject.h>
#include <RealityCore/NodeGraph/NodeEmitContext.h>
#include <RealityCore/Reflection/TypeRegistry.h>
#include <RealityCore/Serialization/ArchiveSerializer.h>

#include <array>
#include <cmath>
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

// Fixed here and not from the CVars: the cooker must give the same bytes on every machine.
constexpr core::CurveLutDesc kLutDesc{64, 0.002f};

// Of a graph that is not trusted: the cost of baking grows with them.
constexpr std::size_t kMaxKeys = 256;

const core::TypeRegistry& CurveTypes()
{
    struct Types
    {
        core::TypeRegistry m_registry{};

        Types()
        {
            core::CurveParamTypes::Register(m_registry);
            m_registry.Freeze();
        }
    };
    static const Types types;
    return types.m_registry;
}

// An empty archive, as in a new node, or one of another type, after changing the variant, is an empty curve: the same
// that the editor shows.
template <class T>
bool Load(core::NodeEmitContext& context, T& object)
{
    const core::GraphObject& stored = context.GetPropertyAs<core::GraphObject>(0);
    if (stored.m_archive.empty())
    {
        return true;
    }
    const core::ArchiveReadResult result = stored.Load(core::ArchiveSerializer(CurveTypes()), object);
    if (result == core::ArchiveReadResult::WrongRootType)
    {
        object = T{};
        return true;
    }
    return result == core::ArchiveReadResult::Success || context.Fail("The curve cannot be read");
}

std::string Number(float value)
{
    return core::CodeNumber::Format(value);
}

// What brings x into [0, 1] on one side, as core::CurveLutInfo says. Nothing for Clamp: the position saturates.
std::string Extrapolate(std::string_view condition, core::CurveExtrapolation mode)
{
    std::string line = "    x = " + std::string(condition) + " ? ";
    switch (mode)
    {
    case core::CurveExtrapolation::Repeat: return line + "x - floor(x) : x;\n";
    case core::CurveExtrapolation::Mirror: return line + "1.0 - abs(1.0 - (x - 2.0 * floor(x / 2.0))) : x;\n";
    default: return {};
    }
}

// Writes the texels and the function "float4 <name>(float time)", which does what CurveLut::Sample does.
bool AddLut(core::NodeEmitContext& context, const std::string& name, const core::CurveLut& lut)
{
    const core::CurveLutInfo& info = lut.GetInfo();
    const std::string count = std::to_string(info.m_texelCount);
    std::string text = "static const float4 " + name + "Texels[" + count + "] =\n{\n";
    for (const glm::vec4& texel : lut.GetTexels())
    {
        if (!std::isfinite(texel.x) || !std::isfinite(texel.y) || !std::isfinite(texel.z) || !std::isfinite(texel.w))
        {
            return context.Fail("The curve has values that are not finite");
        }
        text += "    float4(" + Number(texel.x) + ", " + Number(texel.y) + ", " + Number(texel.z) + ", " +
                Number(texel.w) + "),\n";
    }
    text += "};\n";
    text += "float4 " + name + "(float time)\n{\n";
    text += "    float x = (time - (" + Number(info.m_startTime) + ")) * " + Number(info.m_inverseDuration) + ";\n";
    text += Extrapolate("x < 0.0", info.m_before);
    text += Extrapolate("x > 1.0", info.m_after);
    text += "    const float position = saturate(x) * " + std::to_string(info.m_texelCount - 1) + ".0;\n";
    text += "    const uint index = min(uint(position), " + std::to_string(info.m_texelCount - 2) + "u);\n";
    text += "    return lerp(" + name + "Texels[index], " + name + "Texels[index + 1], position - float(index));\n";
    text += "}\n";
    context.AddPrelude(name, text);
    return true;
}

void AddCurveProperty(core::NodeType& node, std::string name, std::string_view objectType, std::string_view tooltip)
{
    node.m_properties.push_back(Builder::MakeProperty(std::move(name), core::GraphObject{}, tooltip));
    node.m_properties.back().m_objectType = objectType;
    node.m_inputs.push_back(
        Builder::MakeInput("Time", Library::kFloat, 0.0f, "Where to read, in the times of the keys."));
}

template <class T>
void RegisterCurve(Builder& builder, int count, std::string_view objectType)
{
    const std::string_view type = Builder::GetTypeName(count);
    core::NodeType node = Builder::MakeNode("Curve.Sample." + std::string(type), "Sample Curve", "Curve",
                                            "Value of a curve at a time. Changing the curve compiles.", "Curve.Sample",
                                            type);
    AddCurveProperty(node, "Curve", objectType, "The curve.");
    node.m_outputs.push_back(Builder::MakeOutput("Value", type, "The value of the curve."));
    builder.Add(std::move(node), [count](core::NodeEmitContext& context) {
        core::ParameterCurve<T> curve;
        if (!Load(context, curve))
        {
            return false;
        }
        if (!curve.IsValid() || curve.GetKeys().size() > kMaxKeys)
        {
            return context.Fail("The curve is not valid or has too many keys");
        }
        const std::string name = "MaterialGraphCurve" + std::to_string(context.GetNode().m_id.m_value);
        constexpr std::array<std::string_view, 4> kParts{".x", ".xy", ".xyz", ""};
        const std::string time = context.GetInput(0);
        if (!AddLut(context, name, core::CurveLut::Bake(curve, kLutDesc)))
        {
            return false;
        }
        context.SetOutput(0, name + "(" + time + ")" + std::string(kParts[static_cast<std::size_t>(count - 1)]));
        return true;
    });
}

void RegisterGradient(Builder& builder)
{
    core::NodeType node = Builder::MakeNode("Gradient.Sample", "Sample Gradient", "Curve",
                                            "Color and opacity of a gradient at a time. Changing it compiles.");
    AddCurveProperty(node, "Gradient", "ColorGradient", "The gradient.");
    node.m_outputs.push_back(Builder::MakeOutput("RGBA", Library::kFloat4, "Color and opacity."));
    node.m_outputs.push_back(Builder::MakeOutput("RGB", Library::kFloat3, "The color."));
    node.m_outputs.push_back(Builder::MakeOutput("A", Library::kFloat, "The opacity."));
    builder.Add(std::move(node), [](core::NodeEmitContext& context) {
        core::ColorGradient gradient;
        if (!Load(context, gradient))
        {
            return false;
        }
        if (!gradient.IsValid() || gradient.m_color.GetKeys().size() > kMaxKeys ||
            gradient.m_opacity.GetKeys().size() > kMaxKeys)
        {
            return context.Fail("The gradient is not valid or has too many keys");
        }
        const std::string id = std::to_string(context.GetNode().m_id.m_value);
        const std::string name = "MaterialGraphCurve" + id;
        const std::string time = context.GetInput(0);
        if (!AddLut(context, name, core::CurveLut::Bake(gradient, kLutDesc)))
        {
            return false;
        }
        const std::string sample = "Gradient_" + id;
        context.AddLine("const float4 " + sample + " = " + name + "(" + time + ");");
        context.SetOutputInline(0, sample);
        context.SetOutputInline(1, sample + ".rgb");
        context.SetOutputInline(2, sample + ".a");
        return true;
    });
}

} // namespace

void MaterialCurveNodes::Register(MaterialNodeBuilder& builder)
{
    RegisterCurve<float>(builder, 1, "CurveFloat");
    RegisterCurve<glm::vec2>(builder, 2, "CurveVec2");
    RegisterCurve<glm::vec3>(builder, 3, "CurveVec3");
    RegisterCurve<glm::vec4>(builder, 4, "CurveVec4");
    RegisterGradient(builder);
}

} // namespace reality::assetmeta
