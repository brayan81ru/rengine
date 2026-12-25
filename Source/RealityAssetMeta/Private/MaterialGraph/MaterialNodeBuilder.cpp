#include "MaterialNodeBuilder.h"

#include <RealityAssetMeta/MaterialGraph/MaterialNodeLibrary.h>
#include <RealityCore/NodeGraph/NodeEmitContext.h>
#include <RealityCore/NodeGraph/NodeMetadata.h>
#include <RealityCore/Reflection/PropertyMetadata.h>

#include <array>
#include <memory>
#include <utility>

namespace reality::assetmeta
{

namespace
{

class FunctionEmitter final : public core::INodeEmitter
{
public:
    explicit FunctionEmitter(MaterialNodeBuilder::Emit emit)
        : m_emit(std::move(emit))
    {
    }

    bool Emit(core::NodeEmitContext& context) const override { return m_emit(context); }

private:
    MaterialNodeBuilder::Emit m_emit;
};

void Set(core::Metadata& metadata, std::string_view key, std::string_view value)
{
    metadata.insert_or_assign(std::string(key), std::string(value));
}

core::PinDesc MakePin(std::string name, std::string_view type, core::PinCapacity capacity, core::GraphValue value,
                      std::string_view tooltip, std::string_view displayName)
{
    core::PinDesc pin;
    Set(pin.m_metadata, core::NodeMetadata::kDisplayName, displayName.empty() ? std::string_view(name) : displayName);
    Set(pin.m_metadata, core::NodeMetadata::kTooltip, tooltip);
    pin.m_name = std::move(name);
    pin.m_type = core::PinTypeId::FromName(type);
    pin.m_capacity = capacity;
    pin.m_defaultValue = std::move(value);
    return pin;
}

} // namespace

void MaterialNodeBuilder::Add(core::NodeType type, Emit emit)
{
    const std::string name = type.m_name;
    if (m_schema->AddNodeType(std::move(type)))
    {
        m_emitters->Add(name, std::make_unique<FunctionEmitter>(std::move(emit)));
    }
}

core::NodeType MaterialNodeBuilder::MakeNode(std::string name, std::string_view displayName, std::string_view category,
                                             std::string_view tooltip, std::string_view family,
                                             std::string_view variant)
{
    core::NodeType type;
    type.m_name = std::move(name);
    Set(type.m_metadata, core::NodeMetadata::kDisplayName, displayName);
    Set(type.m_metadata, core::NodeMetadata::kCategory, category);
    Set(type.m_metadata, core::NodeMetadata::kTooltip, tooltip);
    if (!family.empty())
    {
        Set(type.m_metadata, core::NodeMetadata::kFamily, family);
        Set(type.m_metadata, core::NodeMetadata::kVariant, variant);
    }
    return type;
}

core::PinDesc MaterialNodeBuilder::MakeInput(std::string name, std::string_view type, core::GraphValue value,
                                             std::string_view tooltip, std::string_view displayName)
{
    return MakePin(std::move(name), type, core::PinCapacity::Single, std::move(value), tooltip, displayName);
}

core::PinDesc MaterialNodeBuilder::MakeOutput(std::string name, std::string_view type, std::string_view tooltip,
                                              std::string_view displayName)
{
    return MakePin(std::move(name), type, core::PinCapacity::Multiple, {}, tooltip, displayName);
}

core::NodePropertyDesc MaterialNodeBuilder::MakeProperty(std::string name, core::GraphValue value,
                                                         std::string_view tooltip)
{
    core::NodePropertyDesc property;
    Set(property.m_metadata, core::PropertyMetadata::kDisplayName, name);
    Set(property.m_metadata, core::PropertyMetadata::kTooltip, tooltip);
    property.m_name = std::move(name);
    property.m_defaultValue = std::move(value);
    return property;
}

void MaterialNodeBuilder::SetRange(core::PinDesc& pin, double low, double high)
{
    pin.m_metadata.insert_or_assign(std::string(core::PropertyMetadata::kMin), low);
    pin.m_metadata.insert_or_assign(std::string(core::PropertyMetadata::kMax), high);
}

void MaterialNodeBuilder::SetSoftRange(core::PinDesc& pin, double low, double high)
{
    pin.m_metadata.insert_or_assign(std::string(core::PropertyMetadata::kSoftMin), low);
    pin.m_metadata.insert_or_assign(std::string(core::PropertyMetadata::kSoftMax), high);
}

core::GraphValue MaterialNodeBuilder::MakeValue(int count, float value)
{
    switch (count)
    {
    case 2: return glm::vec2(value);
    case 3: return glm::vec3(value);
    case 4: return glm::vec4(value);
    default: return value;
    }
}

std::string_view MaterialNodeBuilder::GetTypeName(int count) noexcept
{
    constexpr std::array<std::string_view, 4> kNames{MaterialNodeLibrary::kFloat, MaterialNodeLibrary::kFloat2,
                                                     MaterialNodeLibrary::kFloat3, MaterialNodeLibrary::kFloat4};
    return kNames[static_cast<std::size_t>(count - 1)];
}

} // namespace reality::assetmeta
