#include <RealityCore/Reflection/MetadataValidator.h>

#include <RealityCore/Formats/AssetId.h>
#include <RealityCore/Reflection/PropertyCondition.h>
#include <RealityCore/Reflection/PropertyMetadata.h>
#include <RealityCore/Reflection/TypeInfo.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <string_view>
#include <typeinfo>
#include <variant>

namespace reality::core
{
namespace
{

using Keys = PropertyMetadata;

bool IsOneOf(std::string_view key, std::initializer_list<std::string_view> keys) noexcept
{
    return std::ranges::find(keys, key) != keys.end();
}

bool HasRightValueType(std::string_view key, const MetadataValue& value) noexcept
{
    if (IsOneOf(key, {Keys::kDisplayName, Keys::kTooltip, Keys::kCategory, Keys::kUnit, Keys::kAssetType,
                      Keys::kVisibleIf, Keys::kEnabledIf}))
    {
        return std::holds_alternative<std::string>(value);
    }
    if (IsOneOf(key, {Keys::kOrder, Keys::kMin, Keys::kMax, Keys::kSoftMin, Keys::kSoftMax, Keys::kStep}))
    {
        return std::holds_alternative<double>(value);
    }
    return std::holds_alternative<bool>(value);
}

bool IsNumber(TypeKind kind) noexcept
{
    return kind >= TypeKind::Int8 && kind <= TypeKind::Double;
}

bool FitsKind(std::string_view key, const TypeInfo& type) noexcept
{
    if (IsOneOf(key, {Keys::kDisplayName, Keys::kTooltip, Keys::kOrder, Keys::kHidden, Keys::kReadOnly,
                      Keys::kVisibleIf, Keys::kEnabledIf}))
    {
        return true;
    }
    if (IsOneOf(key, {Keys::kMin, Keys::kMax, Keys::kSoftMin, Keys::kSoftMax, Keys::kStep, Keys::kUnit,
                      Keys::kLogarithmic, Keys::kRadians}))
    {
        return IsNumber(type.m_kind) || (type.m_kind == TypeKind::Vector && IsNumber(type.m_elementType->m_kind));
    }
    if (key == Keys::kColor)
    {
        return type.m_kind == TypeKind::Vector && type.m_elementType->m_kind == TypeKind::Float
            && (type.m_name == "Vec3" || type.m_name == "Vec4");
    }
    if (key == Keys::kAssetType)
    {
        const TypeInfo& element = type.m_kind == TypeKind::Array ? *type.m_elementType : type;
        return element.m_cppType == typeid(AssetId);
    }
    if (key == Keys::kLayerMask)
    {
        return type.m_kind == TypeKind::UInt32;
    }
    if (key == Keys::kMultiline)
    {
        return type.m_kind == TypeKind::String;
    }
    return false; // Category: only of types.
}

// nullptr if the key is not there or its value has another type, which is reported apart.
template <class T>
const T* Get(const Metadata& metadata, std::string_view key) noexcept
{
    const auto found = metadata.find(key);
    return found != metadata.end() ? std::get_if<T>(&found->second) : nullptr;
}

bool IsSet(const Metadata& metadata, std::string_view key) noexcept
{
    const bool* const flag = Get<bool>(metadata, key);
    return flag != nullptr && *flag;
}

std::optional<double> ReadNumber(TypeKind kind, const void* value) noexcept
{
    const auto read = [value]<class T>(T) { return static_cast<double>(*static_cast<const T*>(value)); };
    switch (kind)
    {
    case TypeKind::Int8: return read(std::int8_t{});
    case TypeKind::Int16: return read(std::int16_t{});
    case TypeKind::Int32: return read(std::int32_t{});
    case TypeKind::Int64: return read(std::int64_t{});
    case TypeKind::UInt8: return read(std::uint8_t{});
    case TypeKind::UInt16: return read(std::uint16_t{});
    case TypeKind::UInt32: return read(std::uint32_t{});
    case TypeKind::UInt64: return read(std::uint64_t{});
    case TypeKind::Float: return read(float{});
    case TypeKind::Double: return read(double{});
    default: return std::nullopt;
    }
}

class Checker
{
public:
    std::vector<MetadataIssue> m_issues;

    void CheckType(const TypeInfo& type)
    {
        for (const auto& [key, value] : type.m_metadata)
        {
            if (!CheckKey(type, {}, key, value))
            {
                continue;
            }
            if (!IsOneOf(key, {Keys::kDisplayName, Keys::kTooltip, Keys::kCategory, Keys::kOrder, Keys::kHidden}))
            {
                Report(type, {}, key, "The key is only for properties");
            }
        }
        RequireNames(type, {}, type.m_metadata);
    }

    // object may be null: an element of an array that the default does not have.
    void CheckStruct(const TypeInfo& type, const void* object)
    {
        // A type may contain an array of itself.
        if (std::ranges::find(m_visiting, &type) != m_visiting.end())
        {
            return;
        }
        m_visiting.push_back(&type);
        for (const PropertyInfo& property : type.m_properties)
        {
            if (!property.m_isDeprecated)
            {
                CheckProperty(type, property, object != nullptr ? property.GetPointer(object) : nullptr);
            }
        }
        m_visiting.pop_back();
    }

private:
    void Report(const TypeInfo& type, std::string_view property, std::string_view key, std::string_view message)
    {
        m_issues.push_back({type.m_name, std::string(property), std::string(key), std::string(message)});
    }

    // false if nothing else can be checked about the key.
    bool CheckKey(const TypeInfo& type, std::string_view property, std::string_view key, const MetadataValue& value)
    {
        if (std::ranges::find(Keys::kAll, key) == Keys::kAll.end())
        {
            Report(type, property, key, "Unknown key");
            return false;
        }
        if (!HasRightValueType(key, value))
        {
            Report(type, property, key, "Wrong type of value");
            return false;
        }
        return true;
    }

    void RequireNames(const TypeInfo& type, std::string_view property, const Metadata& metadata)
    {
        for (const std::string_view key : {Keys::kDisplayName, Keys::kTooltip})
        {
            if (!metadata.contains(key))
            {
                Report(type, property, key, "Missing");
            }
        }
    }

    void CheckProperty(const TypeInfo& type, const PropertyInfo& property, const void* value)
    {
        const Metadata& metadata = property.m_metadata;
        const TypeInfo& valueType = *property.m_type;
        bool isOneValue = false;
        for (const auto& [key, keyValue] : metadata)
        {
            if (!CheckKey(type, property.m_name, key, keyValue))
            {
                continue;
            }
            if (!FitsKind(key, valueType))
            {
                Report(type, property.m_name, key, "The key does not fit the kind of the property");
            }
            if (IsOneOf(key, {Keys::kColor, Keys::kAssetType, Keys::kLayerMask, Keys::kMultiline}))
            {
                isOneValue = true;
            }
            if (IsOneOf(key, {Keys::kVisibleIf, Keys::kEnabledIf})
                && !PropertyCondition::IsValid(type, std::get<std::string>(keyValue)))
            {
                Report(type, property.m_name, key, "The condition is not valid");
            }
        }

        const bool isHidden = IsSet(metadata, Keys::kHidden);
        if (!isHidden)
        {
            RequireNames(type, property.m_name, metadata);
        }
        CheckRanges(type, property, value);

        if (!isHidden && !isOneValue)
        {
            CheckNested(valueType, value);
        }
    }

    void CheckRanges(const TypeInfo& type, const PropertyInfo& property, const void* value)
    {
        const Metadata& metadata = property.m_metadata;
        const double* const minimum = Get<double>(metadata, Keys::kMin);
        const double* const maximum = Get<double>(metadata, Keys::kMax);
        const double* const softMinimum = Get<double>(metadata, Keys::kSoftMin);
        const double* const softMaximum = Get<double>(metadata, Keys::kSoftMax);

        if (minimum != nullptr && maximum != nullptr && *minimum > *maximum)
        {
            Report(type, property.m_name, Keys::kMax, "Smaller than Min");
        }
        if ((softMinimum != nullptr) != (softMaximum != nullptr))
        {
            Report(type, property.m_name, softMinimum != nullptr ? Keys::kSoftMax : Keys::kSoftMin,
                   "The soft range needs both ends");
        }
        else if (softMinimum != nullptr && *softMinimum > *softMaximum)
        {
            Report(type, property.m_name, Keys::kSoftMax, "Smaller than SoftMin");
        }
        if (IsSet(metadata, Keys::kLogarithmic) && (softMinimum == nullptr || softMaximum == nullptr))
        {
            Report(type, property.m_name, Keys::kLogarithmic, "Only with the soft range");
        }

        if (value == nullptr || (minimum == nullptr && maximum == nullptr))
        {
            return;
        }
        const TypeInfo& valueType = *property.m_type;
        const bool isVector = valueType.m_kind == TypeKind::Vector;
        const TypeInfo& scalar = isVector ? *valueType.m_elementType : valueType;
        const std::uint32_t count = isVector ? valueType.m_elementCount : 1;
        for (std::uint32_t index = 0; index < count; ++index)
        {
            const std::optional<double> number
                = ReadNumber(scalar.m_kind, static_cast<const std::byte*>(value) + index * scalar.m_size);
            if (number && ((minimum != nullptr && *number < *minimum) || (maximum != nullptr && *number > *maximum)))
            {
                Report(type, property.m_name, minimum != nullptr && *number < *minimum ? Keys::kMin : Keys::kMax,
                       "The default value is out of range");
                return;
            }
        }
    }

    // Structs without any property with metadata are drawn as one value.
    void CheckNested(const TypeInfo& type, const void* value)
    {
        if (type.m_kind == TypeKind::Array)
        {
            const std::size_t size = value != nullptr ? type.m_array.m_getSize(value) : 0;
            for (std::size_t index = 0; index < size; ++index)
            {
                CheckNested(*type.m_elementType, type.m_array.m_getConstElement(value, index));
            }
            if (size == 0)
            {
                CheckNested(*type.m_elementType, nullptr);
            }
        }
        else if (type.m_kind == TypeKind::Struct
                 && std::ranges::any_of(type.m_properties,
                                        [](const PropertyInfo& property) { return !property.m_metadata.empty(); }))
        {
            CheckStruct(type, value);
        }
    }

    std::vector<const TypeInfo*> m_visiting;
};

} // namespace

std::vector<MetadataIssue> MetadataValidator::Validate(const TypeInfo& type, const void* defaults)
{
    Checker checker;
    checker.CheckType(type);
    checker.CheckStruct(type, defaults);
    return std::move(checker.m_issues);
}

} // namespace reality::core
