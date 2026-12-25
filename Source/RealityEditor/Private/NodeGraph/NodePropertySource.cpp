#include <RealityEditor/NodeGraph/NodePropertySource.h>

#include <RealityCore/CurveParams/ColorGradient.h>
#include <RealityCore/Math/Glm.h>
#include <RealityCore/NodeGraph/AnnotatedGraph.h>
#include <RealityCore/NodeGraph/NodeGraphSchema.h>
#include <RealityCore/NodeGraph/NodeType.h>
#include <RealityCore/Reflection/TypeInfo.h>
#include <RealityCore/Reflection/TypeRegistry.h>
#include <RealityCore/Serialization/ArchiveSerializer.h>
#include <RealityEditor/Properties/PropertyAddress.h>

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <variant>

namespace reality::editor
{
namespace
{

constexpr std::string_view kPropertyPrefix = "Property.";
constexpr std::string_view kInputPrefix = "Input.";

struct Field
{
    const core::NodeType* m_type = nullptr;
    std::uint32_t m_index = 0;
    bool m_isInput = false;
};

std::optional<Field> FindField(const core::NodeGraphSchema& schema, const PropertyAddress& address)
{
    const core::NodeType* const type = schema.FindNodeType(address.m_component);
    if (type == nullptr)
    {
        return std::nullopt;
    }
    const std::string_view path = address.m_path;
    if (path.starts_with(kPropertyPrefix))
    {
        const auto index = type->FindProperty(path.substr(kPropertyPrefix.size()));
        return index ? std::optional<Field>(Field{type, *index, false}) : std::nullopt;
    }
    if (path.starts_with(kInputPrefix))
    {
        const auto index = type->FindInput(path.substr(kInputPrefix.size()));
        return index ? std::optional<Field>(Field{type, *index, true}) : std::nullopt;
    }
    return std::nullopt;
}

const core::GraphValue& DefaultOf(const Field& field) noexcept
{
    return field.m_isInput ? field.m_type->m_inputs[field.m_index].m_defaultValue
                           : field.m_type->m_properties[field.m_index].m_defaultValue;
}

template <class T>
constexpr bool kIsEditable = std::is_same_v<T, bool> || std::is_same_v<T, std::int64_t> || std::is_same_v<T, float>
    || std::is_same_v<T, double> || std::is_same_v<T, glm::vec2> || std::is_same_v<T, glm::vec3>
    || std::is_same_v<T, glm::vec4> || std::is_same_v<T, glm::dvec3> || std::is_same_v<T, std::string>;

const core::TypeInfo* TypeOf(const core::TypeRegistry& types, const core::GraphValue& value) noexcept
{
    return std::visit(
        [&types](const auto& held) -> const core::TypeInfo* {
            using T = std::decay_t<decltype(held)>;
            if constexpr (kIsEditable<T>)
            {
                return types.Find<T>();
            }
            else
            {
                return nullptr;
            }
        },
        value);
}

PropertyValue Make(const core::TypeRegistry& types, const core::GraphValue& value)
{
    return std::visit(
        [&types](const auto& held) -> PropertyValue {
            using T = std::decay_t<decltype(held)>;
            if constexpr (kIsEditable<T>)
            {
                auto owner = std::make_shared<T>(held);
                void* const pointer = owner.get();
                return {types.Find<T>(), std::move(owner), pointer};
            }
            else
            {
                return {};
            }
        },
        value);
}

// next with the components that the mask leaves out taken from current.
core::GraphValue Merge(const core::GraphValue& current, const PropertyValue& next, std::uint8_t components)
{
    return std::visit(
        [&next, components](const auto& held) -> core::GraphValue {
            using T = std::decay_t<decltype(held)>;
            if constexpr (kIsEditable<T>)
            {
                T result = *next.Get<T>();
                if constexpr (std::is_same_v<T, glm::vec2> || std::is_same_v<T, glm::vec3>
                              || std::is_same_v<T, glm::vec4> || std::is_same_v<T, glm::dvec3>)
                {
                    for (glm::length_t i = 0; i < T::length(); ++i)
                    {
                        if ((components & (1u << i)) == 0)
                        {
                            result[i] = held[i];
                        }
                    }
                }
                return result;
            }
            else
            {
                return held;
            }
        },
        current);
}

// The objects that have drawers: curves and gradients. visit is called with a null pointer of the type.
template <class Visit>
bool VisitObjectType(std::string_view name, Visit&& visit)
{
    const auto is = [&]<class T>(const char* expected, const T* none) {
        if (name != expected)
        {
            return false;
        }
        visit(none);
        return true;
    };
    return is("CurveFloat", static_cast<const core::ParameterCurve<float>*>(nullptr))
        || is("CurveVec2", static_cast<const core::ParameterCurve<glm::vec2>*>(nullptr))
        || is("CurveVec3", static_cast<const core::ParameterCurve<glm::vec3>*>(nullptr))
        || is("CurveVec4", static_cast<const core::ParameterCurve<glm::vec4>*>(nullptr))
        || is("ColorGradient", static_cast<const core::ColorGradient*>(nullptr));
}

// Null: the field is not an object, or tools cannot edit it.
const std::string* ObjectTypeOf(const Field& field) noexcept
{
    if (field.m_isInput)
    {
        return nullptr;
    }
    const core::NodePropertyDesc& property = field.m_type->m_properties[field.m_index];
    return std::holds_alternative<core::GraphObject>(property.m_defaultValue) && !property.m_objectType.empty()
        ? &property.m_objectType
        : nullptr;
}

const core::TypeInfo* TypeOfField(const core::TypeRegistry& types, const Field& field) noexcept
{
    const std::string* const object = ObjectTypeOf(field);
    return object != nullptr ? types.FindByName(*object) : TypeOf(types, DefaultOf(field));
}

// An empty archive, as in a new node, is a new object.
PropertyValue MakeObject(const core::TypeRegistry& types, std::string_view name, const core::GraphValue& value)
{
    PropertyValue result;
    const core::GraphObject* const object = std::get_if<core::GraphObject>(&value);
    VisitObjectType(name, [&]<class T>(const T*) {
        const core::TypeInfo* const type = types.Find<T>();
        if (type == nullptr || object == nullptr)
        {
            return;
        }
        auto owner = std::make_shared<T>();
        if (!object->m_archive.empty()
            && object->Load(core::ArchiveSerializer(types), *owner) != core::ArchiveReadResult::Success)
        {
            *owner = T{};
        }
        void* const pointer = owner.get();
        result = {type, std::move(owner), pointer};
    });
    return result;
}

PropertyValue MakeField(const core::TypeRegistry& types, const Field& field, const core::GraphValue& value)
{
    const std::string* const object = ObjectTypeOf(field);
    return object != nullptr ? MakeObject(types, *object, value) : Make(types, value);
}

std::optional<core::GraphValue> StoreObject(const core::TypeRegistry& types, std::string_view name,
                                            const PropertyValue& value)
{
    std::optional<core::GraphValue> result;
    VisitObjectType(name, [&]<class T>(const T*) {
        if (const T* const held = value.Get<T>())
        {
            const core::ArchiveSerializer serializer(types);
            if (auto object = core::GraphObject::Store(serializer, *held))
            {
                // A new object is stored as the empty archive of a new node: undoing its first edit leaves the node
                // as it was.
                const auto untouched = core::GraphObject::Store(serializer, T{});
                result = untouched && *object == *untouched ? core::GraphObject{} : std::move(*object);
            }
        }
    });
    return result;
}

} // namespace

std::vector<PropertyAddress> NodePropertySource::GetProperties(core::NodeId node) const
{
    std::vector<PropertyAddress> result;
    if (const core::GraphNode* const found = m_graph.m_graph.FindNode(node))
    {
        for (const core::NodePropertyDesc& property : found->m_type->m_properties)
        {
            result.push_back({found->m_type->m_name, std::string(kPropertyPrefix) + property.m_name});
        }
    }
    return result;
}

std::vector<PropertyAddress> NodePropertySource::GetInputs(core::NodeId node) const
{
    std::vector<PropertyAddress> result;
    if (const core::GraphNode* const found = m_graph.m_graph.FindNode(node))
    {
        for (const core::PinDesc& pin : found->m_type->m_inputs)
        {
            if (TypeOf(m_types, pin.m_defaultValue) != nullptr)
            {
                result.push_back({found->m_type->m_name, std::string(kInputPrefix) + pin.m_name});
            }
        }
    }
    return result;
}

PropertyDescription NodePropertySource::Describe(const PropertyAddress& address) const
{
    const auto field = FindField(m_graph.m_graph.GetSchema(), address);
    if (!field)
    {
        return {};
    }
    const core::TypeInfo* const type = TypeOfField(m_types, *field);
    if (type == nullptr)
    {
        return {};
    }
    if (field->m_isInput)
    {
        const core::PinDesc& pin = field->m_type->m_inputs[field->m_index];
        return {type, &pin.m_metadata, pin.m_name};
    }
    const core::NodePropertyDesc& property = field->m_type->m_properties[field->m_index];
    return {type, &property.m_metadata, property.m_name};
}

PropertyValue NodePropertySource::Read(PropertyObject object, const PropertyAddress& address) const
{
    const auto field = FindField(m_graph.m_graph.GetSchema(), address);
    const core::GraphNode* const node = m_graph.m_graph.FindNode({static_cast<std::uint32_t>(object.m_id)});
    if (!field || node == nullptr || node->m_type != field->m_type)
    {
        return {};
    }
    return MakeField(m_types, *field,
                     field->m_isInput ? node->m_inputValues[field->m_index] : node->m_properties[field->m_index]);
}

PropertyValue NodePropertySource::ReadDefault(const PropertyAddress& address) const
{
    const auto field = FindField(m_graph.m_graph.GetSchema(), address);
    return field ? MakeField(m_types, *field, DefaultOf(*field)) : PropertyValue{};
}

PropertyWriteResult NodePropertySource::Write(PropertyObject object, const PropertyAddress& address,
                                              const PropertyValue& value, std::uint8_t components)
{
    const auto field = FindField(m_graph.m_graph.GetSchema(), address);
    const core::NodeId id{static_cast<std::uint32_t>(object.m_id)};
    const core::GraphNode* const node = m_graph.m_graph.FindNode(id);
    if (!field || node == nullptr || node->m_type != field->m_type)
    {
        return PropertyWriteResult::NotFound;
    }
    if (IsReadOnly(object, address))
    {
        return PropertyWriteResult::ReadOnly;
    }
    if (value.m_type == nullptr || value.m_type != TypeOfField(m_types, *field))
    {
        return PropertyWriteResult::Rejected;
    }
    core::GraphValue next;
    if (const std::string* const objectType = ObjectTypeOf(*field))
    {
        auto stored = StoreObject(m_types, *objectType, value);
        if (!stored)
        {
            return PropertyWriteResult::Rejected;
        }
        next = std::move(*stored);
    }
    else
    {
        next = Merge(field->m_isInput ? node->m_inputValues[field->m_index] : node->m_properties[field->m_index], value,
                     components);
    }
    const core::GraphEditResult result = field->m_isInput ? m_graph.m_graph.SetInputValue(id, field->m_index, next)
                                                          : m_graph.m_graph.SetProperty(id, field->m_index, next);
    return result == core::GraphEditResult::Success ? PropertyWriteResult::Success : PropertyWriteResult::Rejected;
}

bool NodePropertySource::IsReadOnly(PropertyObject object, const PropertyAddress& address) const
{
    const auto field = FindField(m_graph.m_graph.GetSchema(), address);
    return field && field->m_isInput
        && !m_graph.m_graph.GetIncoming({static_cast<std::uint32_t>(object.m_id)}, field->m_index).empty();
}

} // namespace reality::editor
