#include <RealityCore/NodeGraph/NodeGraphSchema.h>

#include <RealityCore/Assert/Assert.h>

#include <cstdint>
#include <map>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace reality::core
{
namespace
{

template <class Desc>
bool HaveUniqueNames(const std::vector<Desc>& descriptions)
{
    std::unordered_set<std::string_view> names;
    for (const Desc& description : descriptions)
    {
        if (description.m_name.empty() || !names.insert(description.m_name).second)
        {
            return false;
        }
    }
    return true;
}

} // namespace

// Node based containers: the addresses of the descriptions never change.
struct NodeGraphSchema::Impl
{
    std::unordered_map<std::uint64_t, PinType> m_pinTypes;
    std::map<std::pair<std::uint64_t, std::uint64_t>, PinConversion> m_conversions;
    std::vector<std::unique_ptr<const NodeType>> m_nodeTypes; // In registration order.
    std::unordered_map<std::string_view, const NodeType*> m_nodeTypesByName;
    bool m_isFrozen = false;
};

NodeGraphSchema::NodeGraphSchema()
    : m_impl(std::make_unique<Impl>())
{
}

NodeGraphSchema::~NodeGraphSchema() = default;

bool NodeGraphSchema::AddPinType(PinType type)
{
    const PinTypeId id = PinTypeId::FromName(type.m_name);
    const bool isValid = !m_impl->m_isFrozen && !type.m_name.empty() && id.m_value != 0 &&
                         !m_impl->m_pinTypes.contains(id.m_value) &&
                         (type.m_kind == PinKind::Value || type.m_valueType == GraphValueType::None);
    REALITY_ASSERT_MSG(isValid, "Invalid or repeated pin type, or the schema is frozen");
    if (isValid)
    {
        m_impl->m_pinTypes.emplace(id.m_value, std::move(type));
    }
    return isValid;
}

bool NodeGraphSchema::AddConversion(const PinConversion& conversion)
{
    const PinType* const from = FindPinType(conversion.m_from);
    const PinType* const to = FindPinType(conversion.m_to);
    const bool isValid = !m_impl->m_isFrozen && from != nullptr && to != nullptr && from != to &&
                         from->m_kind == PinKind::Value && to->m_kind == PinKind::Value &&
                         (conversion.m_convert != nullptr || from->m_valueType == to->m_valueType) &&
                         FindConversion(conversion.m_from, conversion.m_to) == nullptr;
    REALITY_ASSERT_MSG(isValid, "Invalid or repeated conversion, or the schema is frozen");
    if (isValid)
    {
        m_impl->m_conversions.emplace(std::pair(conversion.m_from.m_value, conversion.m_to.m_value), conversion);
    }
    return isValid;
}

bool NodeGraphSchema::AddNodeType(NodeType type)
{
    bool isValid = !m_impl->m_isFrozen && !type.m_name.empty() && type.m_version != 0 &&
                   !m_impl->m_nodeTypesByName.contains(type.m_name) && HaveUniqueNames(type.m_inputs) &&
                   HaveUniqueNames(type.m_outputs) && HaveUniqueNames(type.m_properties);

    type.m_isFlowNode = false;
    const auto checkPins = [&](const std::vector<PinDesc>& pins, bool areInputs)
    {
        for (const PinDesc& pin : pins)
        {
            const PinType* const pinType = FindPinType(pin.m_type);
            if (pinType == nullptr ||
                (areInputs && GetGraphValueType(pin.m_defaultValue) != pinType->m_valueType))
            {
                isValid = false;
                return;
            }
            type.m_isFlowNode = type.m_isFlowNode || pinType->m_kind == PinKind::Flow;
        }
    };
    checkPins(type.m_inputs, true);
    checkPins(type.m_outputs, false);

    REALITY_ASSERT_MSG(isValid, "Invalid or repeated node type, or the schema is frozen");
    if (isValid)
    {
        auto stored = std::make_unique<const NodeType>(std::move(type));
        m_impl->m_nodeTypesByName.emplace(stored->m_name, stored.get());
        m_impl->m_nodeTypes.push_back(std::move(stored));
    }
    return isValid;
}

void NodeGraphSchema::Freeze() noexcept
{
    m_impl->m_isFrozen = true;
}

bool NodeGraphSchema::IsFrozen() const noexcept
{
    return m_impl->m_isFrozen;
}

const PinType* NodeGraphSchema::FindPinType(PinTypeId id) const noexcept
{
    const auto found = m_impl->m_pinTypes.find(id.m_value);
    return found != m_impl->m_pinTypes.end() ? &found->second : nullptr;
}

const PinConversion* NodeGraphSchema::FindConversion(PinTypeId from, PinTypeId to) const noexcept
{
    const auto found = m_impl->m_conversions.find(std::pair(from.m_value, to.m_value));
    return found != m_impl->m_conversions.end() ? &found->second : nullptr;
}

const NodeType* NodeGraphSchema::FindNodeType(std::string_view name) const noexcept
{
    const auto found = m_impl->m_nodeTypesByName.find(name);
    return found != m_impl->m_nodeTypesByName.end() ? found->second : nullptr;
}

bool NodeGraphSchema::IsCompatible(PinTypeId from, PinTypeId to) const noexcept
{
    return FindPinType(from) != nullptr && (from == to || FindConversion(from, to) != nullptr);
}

std::vector<const NodeType*> NodeGraphSchema::GetNodeTypes() const
{
    std::vector<const NodeType*> types;
    types.reserve(m_impl->m_nodeTypes.size());
    for (const std::unique_ptr<const NodeType>& type : m_impl->m_nodeTypes)
    {
        types.push_back(type.get());
    }
    return types;
}

} // namespace reality::core
