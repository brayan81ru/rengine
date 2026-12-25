#include <SettingsJson.h>

#include <RealityCore/Reflection/TypeInfo.h>
#include <RealityCore/Reflection/ValueComparer.h>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>

namespace reality::assetmeta
{

bool SettingsJson::Read(const core::TypeInfo& type, const rapidjson::Value& value, void* object,
                        const std::string& path, std::vector<std::string>& errors)
{
    const auto fail = [&](const char* expected) {
        errors.push_back(path + ": expected " + expected);
        return false;
    };
    switch (type.m_kind)
    {
    case core::TypeKind::Bool:
        if (!value.IsBool())
        {
            return fail("true or false");
        }
        *static_cast<bool*>(object) = value.GetBool();
        return true;
    case core::TypeKind::UInt32:
        if (!value.IsUint())
        {
            return fail("a whole number, not negative");
        }
        *static_cast<std::uint32_t*>(object) = value.GetUint();
        return true;
    case core::TypeKind::Float:
    {
        const double number = value.IsNumber() ? value.GetDouble() : std::numeric_limits<double>::infinity();
        if (!std::isfinite(number) || std::abs(number) > static_cast<double>(std::numeric_limits<float>::max()))
        {
            return fail("a number");
        }
        *static_cast<float*>(object) = static_cast<float>(number);
        return true;
    }
    case core::TypeKind::String:
        if (!value.IsString() || JsonText::View(value).find('\0') != std::string_view::npos)
        {
            return fail("a text");
        }
        *static_cast<std::string*>(object) = JsonText::View(value);
        return true;
    case core::TypeKind::Enum:
        for (const core::EnumValue& candidate : type.m_enumValues)
        {
            if (value.IsString() && JsonText::View(value) == candidate.m_name)
            {
                // The enums of the settings are of one byte.
                *static_cast<std::uint8_t*>(object) = static_cast<std::uint8_t>(candidate.m_value);
                return true;
            }
        }
        return fail("the name of one of its values");
    case core::TypeKind::Array:
    {
        if (!value.IsArray())
        {
            return fail("a list");
        }
        type.m_array.m_resize(object, 0);
        type.m_array.m_resize(object, value.Size());
        bool isValid = true;
        for (rapidjson::SizeType i = 0; i < value.Size(); ++i)
        {
            isValid = Read(*type.m_elementType, value[i], type.m_array.m_getElement(object, i),
                           path + "[" + std::to_string(i) + "]", errors) &&
                      isValid;
        }
        return isValid;
    }
    case core::TypeKind::Struct:
    {
        if (!value.IsObject())
        {
            return fail("an object");
        }
        bool isValid = true;
        std::vector<const core::PropertyInfo*> found;
        for (const auto& member : value.GetObject())
        {
            const std::string_view name = JsonText::View(member.name);
            const auto property =
                std::find_if(type.m_properties.begin(), type.m_properties.end(),
                             [name](const core::PropertyInfo& candidate) { return candidate.m_name == name; });
            const std::string memberPath = path + "." + std::string(name);
            if (property == type.m_properties.end() ||
                std::find(found.begin(), found.end(), &*property) != found.end())
            {
                errors.push_back(memberPath +
                                 (property == type.m_properties.end() ? ": unknown key" : ": repeated key"));
                isValid = false;
                continue;
            }
            found.push_back(&*property);
            isValid = Read(*property->m_type, member.value, property->GetPointer(object), memberPath, errors) && isValid;
        }
        return isValid;
    }
    default:
        return fail("a supported type");
    }
}

void SettingsJson::Write(JsonText::Writer& writer, const core::TypeInfo& type, const void* object, void* defaults)
{
    switch (type.m_kind)
    {
    case core::TypeKind::Bool:
        writer.Bool(*static_cast<const bool*>(object));
        break;
    case core::TypeKind::UInt32:
        writer.Uint(*static_cast<const std::uint32_t*>(object));
        break;
    case core::TypeKind::Float:
    {
        // The shortest text of the float, not of the double that holds it.
        char buffer[32];
        const auto result = std::to_chars(buffer, buffer + sizeof(buffer), *static_cast<const float*>(object));
        writer.RawValue(buffer, static_cast<std::size_t>(result.ptr - buffer), rapidjson::kNumberType);
        break;
    }
    case core::TypeKind::String:
        JsonText::String(writer, *static_cast<const std::string*>(object));
        break;
    case core::TypeKind::Enum:
    {
        const std::uint8_t number = *static_cast<const std::uint8_t*>(object);
        for (const core::EnumValue& candidate : type.m_enumValues)
        {
            if (candidate.m_value == number)
            {
                JsonText::String(writer, candidate.m_name);
                return;
            }
        }
        writer.Null(); // Rejected when read: SettingsValidator says why.
        break;
    }
    case core::TypeKind::Array:
    {
        // The elements leave out what has its default value: one is added to the default array, which is of the
        // caller, to know them.
        const core::TypeInfo& element = *type.m_elementType;
        void* standard = nullptr;
        if (defaults != nullptr)
        {
            type.m_array.m_resize(defaults, 1);
            standard = type.m_array.m_getElement(defaults, 0);
        }
        writer.StartArray();
        for (std::size_t i = 0; i < type.m_array.m_getSize(object); ++i)
        {
            Write(writer, element, type.m_array.m_getConstElement(object, i), standard);
        }
        writer.EndArray();
        break;
    }
    case core::TypeKind::Struct:
        writer.StartObject();
        for (const core::PropertyInfo& property : type.m_properties)
        {
            const void* const value = property.GetPointer(object);
            void* const standard = defaults != nullptr ? property.GetPointer(defaults) : nullptr;
            if (standard != nullptr && core::ValueComparer::AreEqual(*property.m_type, value, standard))
            {
                continue;
            }
            JsonText::Key(writer, property.m_name);
            Write(writer, *property.m_type, value, standard);
        }
        writer.EndObject();
        break;
    default:
        writer.Null();
        break;
    }
}

} // namespace reality::assetmeta
