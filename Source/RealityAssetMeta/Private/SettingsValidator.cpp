#include <RealityAssetMeta/SettingsValidator.h>

#include <RealityAssetMeta/AssetMetaTypes.h>

#include <RealityCore/Assets/AssetPath.h>
#include <RealityCore/Reflection/PropertyMetadata.h>
#include <RealityCore/Reflection/TypeInfo.h>
#include <RealityCore/Reflection/TypeRegistry.h>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <set>
#include <system_error>
#include <tuple>
#include <variant>

namespace reality::assetmeta
{

namespace
{

const core::TypeRegistry& OwnTypes()
{
    static const auto registry = [] {
        auto types = std::make_unique<core::TypeRegistry>();
        AssetMetaTypes::Register(*types);
        types->Freeze();
        return types;
    }();
    return *registry;
}

// The ranges are those of the metadata, which the inspector shows too.
void CheckRanges(const core::TypeInfo& type, const void* object, const std::string& prefix,
                 std::vector<std::string>& messages)
{
    for (const core::PropertyInfo& property : type.m_properties)
    {
        const std::string path = prefix + property.m_name;
        const void* const value = property.GetPointer(object);
        const core::TypeInfo& valueType = *property.m_type;
        if (valueType.m_kind == core::TypeKind::Struct)
        {
            CheckRanges(valueType, value, path + ".", messages);
            continue;
        }
        if (valueType.m_kind == core::TypeKind::Enum)
        {
            const std::uint8_t number = *static_cast<const std::uint8_t*>(value); // All of them are of one byte.
            if (std::none_of(valueType.m_enumValues.begin(), valueType.m_enumValues.end(),
                             [number](const core::EnumValue& candidate) { return candidate.m_value == number; }))
            {
                messages.push_back(path + ": not one of its values");
            }
            continue;
        }
        double number = 0.0;
        if (valueType.m_kind == core::TypeKind::Float)
        {
            number = static_cast<double>(*static_cast<const float*>(value));
        }
        else if (valueType.m_kind == core::TypeKind::UInt32)
        {
            number = static_cast<double>(*static_cast<const std::uint32_t*>(value));
        }
        else
        {
            continue;
        }
        const auto low = property.m_metadata.find(core::PropertyMetadata::kMin);
        const auto high = property.m_metadata.find(core::PropertyMetadata::kMax);
        if (!std::isfinite(number))
        {
            messages.push_back(path + ": not a finite number");
        }
        else if (low != property.m_metadata.end() && high != property.m_metadata.end())
        {
            // In float for floats, so that 0.99 written as a float is not above 0.99.
            const bool isFloat = valueType.m_kind == core::TypeKind::Float;
            const double minimum = std::get<double>(low->second);
            const double maximum = std::get<double>(high->second);
            const double smallest = isFloat ? static_cast<double>(static_cast<float>(minimum)) : minimum;
            const double largest = isFloat ? static_cast<double>(static_cast<float>(maximum)) : maximum;
            if (number < smallest || number > largest)
            {
                const auto text = [](double bound) {
                    char buffer[32];
                    const auto result = std::to_chars(buffer, buffer + sizeof(buffer), static_cast<float>(bound));
                    return std::string(buffer, result.ptr);
                };
                messages.push_back(path + ": out of range, from " + text(minimum) + " to " + text(maximum));
            }
        }
    }
}

bool ReadCodepoint(std::string_view text, std::uint32_t& value)
{
    const char* const end = text.data() + text.size();
    const auto [parsed, error] = std::from_chars(text.data(), end, value, 16);
    return !text.empty() && error == std::errc{} && parsed == end && value <= 0x10FFFF;
}

// The syntax of the FontCharset of the cooker.
bool AreCharacters(std::string_view text)
{
    for (std::size_t start = 0; start <= text.size();)
    {
        const std::size_t comma = std::min(text.find(',', start), text.size());
        const std::string_view token = text.substr(start, comma - start);
        const std::size_t dash = token.find('-');
        std::uint32_t first = 0;
        std::uint32_t last = 0;
        if (!ReadCodepoint(token.substr(0, dash), first))
        {
            return false;
        }
        last = first;
        if ((dash != std::string_view::npos && !ReadCodepoint(token.substr(dash + 1), last)) || last < first ||
            (first <= 0xDFFF && last >= 0xD800))
        {
            return false;
        }
        start = comma + 1;
    }
    return true;
}

template <class Variant>
std::vector<std::string> CheckAll(const Variant& settings)
{
    std::vector<std::string> messages;
    if (const core::TypeInfo* const type = AssetMetaTypes::GetType(OwnTypes(), settings))
    {
        Variant& readable = const_cast<Variant&>(settings); // Only read.
        CheckRanges(*type, AssetMetaTypes::GetData(readable), {}, messages);
    }
    return messages;
}

} // namespace

std::vector<std::string> SettingsValidator::Validate(const AssetImportSettings& settings)
{
    std::vector<std::string> messages = CheckAll(settings);
    const ModelImportSettings* const model = std::get_if<ModelImportSettings>(&settings);
    if (model == nullptr)
    {
        return messages;
    }
    if (model->m_materialMode != ModelMaterialMode::External && !model->m_materials.empty())
    {
        messages.push_back("Materials: only with the material mode External");
    }
    std::set<std::tuple<bool, std::string, std::uint32_t>> keys;
    for (std::size_t i = 0; i < model->m_materials.size(); ++i)
    {
        const ModelMaterialSlot& slot = model->m_materials[i];
        const std::string path = "Materials[" + std::to_string(i) + "]";
        if (slot.m_isUnnamed && !slot.m_name.empty())
        {
            messages.push_back(path + ": a slot of primitives without material has no name");
        }
        if (slot.m_name.find('\0') != std::string::npos)
        {
            messages.push_back(path + ": the name has a zero character");
        }
        if (!slot.m_material.empty() &&
            (!core::AssetPath::IsValid(slot.m_material) || !slot.m_material.ends_with(".rmat")))
        {
            messages.push_back(path + ".Material: not the asset path of a .rmat");
        }
        if (!keys.emplace(slot.m_isUnnamed, slot.m_name, slot.m_occurrence).second)
        {
            messages.push_back(path + ": the slot is repeated");
        }
    }
    return messages;
}

std::vector<std::string> SettingsValidator::Validate(const AssetCookSettings& settings)
{
    std::vector<std::string> messages = CheckAll(settings);
    if (const FontCookSettings* const font = std::get_if<FontCookSettings>(&settings);
        font != nullptr && !AreCharacters(font->m_characters))
    {
        messages.push_back("Characters: expected code points in hexadecimal and ranges, such as \"20-7E,2026\"");
    }
    return messages;
}

} // namespace reality::assetmeta
