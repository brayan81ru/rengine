#include <RealityAssetMeta/MaterialGraph/MaterialNodeLibrary.h>

#include "MaterialCurveNodes.h"
#include "MaterialMathNodes.h"
#include "MaterialNodeBuilder.h"
#include "MaterialValueNodes.h"
#include "MaterialVectorNodes.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Material/MaterialShaderRegistry.h>
#include <RealityCore/NodeGraph/NodeEmitContext.h>
#include <RealityCore/Reflection/PropertyMetadata.h>

#include <array>
#include <cstddef>
#include <cstdint>

namespace reality::assetmeta
{

namespace
{

// The same rules as HlslLanguage, for core::GraphProgram.
template <int To>
core::GraphValue ConvertValue(const core::GraphValue& value)
{
    glm::vec4 result(0.0f, 0.0f, 0.0f, 1.0f);
    if (const float* const number = std::get_if<float>(&value))
    {
        result = glm::vec4(*number);
    }
    else if (const glm::vec2* const two = std::get_if<glm::vec2>(&value))
    {
        result = glm::vec4(two->x, two->y, 0.0f, 1.0f);
    }
    else if (const glm::vec3* const three = std::get_if<glm::vec3>(&value))
    {
        result = glm::vec4(three->x, three->y, three->z, 1.0f);
    }
    else if (const glm::vec4* const four = std::get_if<glm::vec4>(&value))
    {
        result = *four;
    }
    if constexpr (To == 1)
    {
        return result.x;
    }
    else if constexpr (To == 2)
    {
        return glm::vec2(result.x, result.y);
    }
    else if constexpr (To == 3)
    {
        return glm::vec3(result.x, result.y, result.z);
    }
    else
    {
        return result;
    }
}

void AddPinTypes(core::NodeGraphSchema& schema)
{
    using core::GraphValueType;
    constexpr std::array<GraphValueType, 4> kValues{GraphValueType::Float, GraphValueType::Vec2, GraphValueType::Vec3,
                                                    GraphValueType::Vec4};
    constexpr std::array kConverters{&ConvertValue<1>, &ConvertValue<2>, &ConvertValue<3>, &ConvertValue<4>};
    for (int count = 1; count <= 4; ++count)
    {
        schema.AddPinType({std::string(MaterialNodeBuilder::GetTypeName(count)), core::PinKind::Value,
                           kValues[static_cast<std::size_t>(count - 1)]});
    }
    schema.AddPinType(
        {std::string(MaterialNodeLibrary::kTexture), core::PinKind::Value, GraphValueType::None});
    schema.AddPinType(
        {std::string(MaterialNodeLibrary::kNormalTexture), core::PinKind::Value, GraphValueType::None});
    for (int from = 1; from <= 4; ++from)
    {
        for (int to = 1; to <= 4; ++to)
        {
            if (from != to)
            {
                schema.AddConversion({core::PinTypeId::FromName(MaterialNodeBuilder::GetTypeName(from)),
                                      core::PinTypeId::FromName(MaterialNodeBuilder::GetTypeName(to)),
                                      kConverters[static_cast<std::size_t>(to - 1)]});
            }
        }
    }
}

// "baseColor" gives "Base Color", and "Core_PBR" gives "Core PBR".
std::string Spaced(std::string_view name)
{
    std::string result;
    for (const char c : name)
    {
        const bool isUpper = c >= 'A' && c <= 'Z';
        if (result.empty() && c >= 'a' && c <= 'z')
        {
            result += static_cast<char>(c - 'a' + 'A');
            continue;
        }
        if (c == '_')
        {
            result += ' ';
            continue;
        }
        if (isUpper && !result.empty() && result.back() >= 'a' && result.back() <= 'z')
        {
            result += ' ';
        }
        result += c;
    }
    return result;
}

void AddOutputNode(MaterialNodeBuilder& builder, const core::ShaderBaseDesc& base)
{
    core::NodeType node =
        MaterialNodeBuilder::MakeNode(MaterialNodeLibrary::GetOutputNode(base.m_name), Spaced(base.m_name) + " Output",
                                      "Output", "The surface that the shader base " + base.m_name + " lights.");
    for (const core::SurfaceFieldDesc& field : base.m_surfaceFields)
    {
        const int count = static_cast<int>(field.m_type);
        const std::array<float, 4>& value = field.m_defaultValue;
        core::GraphValue constant = value[0];
        if (count == 2)
        {
            constant = glm::vec2(value[0], value[1]);
        }
        else if (count == 3)
        {
            constant = glm::vec3(value[0], value[1], value[2]);
        }
        else if (count == 4)
        {
            constant = glm::vec4(value[0], value[1], value[2], value[3]);
        }
        const std::string displayName = Spaced(field.m_name);
        node.m_inputs.push_back(MaterialNodeBuilder::MakeInput(field.m_name, MaterialNodeBuilder::GetTypeName(count),
                                                               constant, displayName + " of the surface.",
                                                               displayName));
        if (count >= 3 && (field.m_name == "baseColor" || field.m_name == "emission"))
        {
            node.m_inputs.back().m_metadata.emplace(core::PropertyMetadata::kColor, true);
        }
    }
    builder.Add(std::move(node), [](core::NodeEmitContext& context) {
        const core::NodeType& type = *context.GetNode().m_type;
        for (std::uint32_t i = 0; i < type.m_inputs.size(); ++i)
        {
            // What is neither connected nor changed keeps MakeDefaultMaterialSurface.
            if (context.IsConnected(i) || context.GetNode().m_inputValues[i] != type.m_inputs[i].m_defaultValue)
            {
                context.AddLine("surface." + type.m_inputs[i].m_name + " = " + context.GetInput(i) + ";");
            }
        }
        return true;
    });
}

} // namespace

struct MaterialNodeLibrary::Impl
{
    core::NodeGraphSchema m_schema{};
    core::NodeImplementationRegistry<core::INodeEmitter> m_emitters{m_schema};
};

MaterialNodeLibrary::MaterialNodeLibrary(const core::MaterialShaderRegistry& shaders)
    : m_impl(std::make_unique<Impl>())
{
    REALITY_ASSERT_MSG(shaders.IsFrozen(), "The registry of material shaders must be frozen");
    AddPinTypes(m_impl->m_schema);
    MaterialNodeBuilder builder(m_impl->m_schema, m_impl->m_emitters);
    for (const core::ShaderBaseDesc* const base : shaders.GetShaderBases())
    {
        AddOutputNode(builder, *base);
    }
    MaterialValueNodes::Register(builder);
    MaterialMathNodes::Register(builder);
    MaterialVectorNodes::Register(builder);
    MaterialCurveNodes::Register(builder);
    m_impl->m_schema.Freeze();
}

MaterialNodeLibrary::~MaterialNodeLibrary() = default;

const core::NodeGraphSchema& MaterialNodeLibrary::GetSchema() const noexcept
{
    return m_impl->m_schema;
}

const core::NodeImplementationRegistry<core::INodeEmitter>& MaterialNodeLibrary::GetEmitters() const noexcept
{
    return m_impl->m_emitters;
}

std::string MaterialNodeLibrary::GetOutputNode(std::string_view shaderBase)
{
    return std::string(kOutputPrefix) + std::string(shaderBase);
}

std::optional<std::string_view> MaterialNodeLibrary::GetShaderBase(const core::NodeType& node) noexcept
{
    const std::string_view name = node.m_name;
    if (!name.starts_with(kOutputPrefix))
    {
        return std::nullopt;
    }
    return name.substr(kOutputPrefix.size());
}

bool MaterialNodeLibrary::IsParameter(const core::NodeType& node) noexcept
{
    return node.m_name.starts_with("Parameter.") && node.FindProperty(kNameProperty).has_value();
}

bool MaterialNodeLibrary::IsTexture(const core::NodeType& node) noexcept
{
    return node.m_name.starts_with("Texture.") && node.FindProperty(kNameProperty).has_value();
}

} // namespace reality::assetmeta
