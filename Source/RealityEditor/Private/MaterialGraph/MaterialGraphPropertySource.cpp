#include <RealityEditor/MaterialGraph/MaterialGraphPropertySource.h>

#include <RealityAssetMeta/MaterialGraph/MaterialGraphSource.h>
#include <RealityCore/Math/Glm.h>
#include <RealityCore/Reflection/PropertyMetadata.h>
#include <RealityCore/Reflection/TypeRegistry.h>
#include <RealityEditor/Properties/PropertyAddress.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <memory>
#include <utility>
#include <variant>

namespace reality::editor
{
namespace
{

using core::PropertyMetadata;

constexpr std::string_view kMaterial = "Material";
constexpr std::string_view kParameters = "Parameters";
constexpr std::string_view kTextures = "Textures";

enum class Field
{
    Value,
    DisplayName,
    Tooltip,
    Category,
    Unit,
    HasRange,
    Min,
    Max,
    AddressU,
    AddressV,
    Filter,
    TexCoord
};

struct Address
{
    std::string_view m_name{};
    Field m_field = Field::Value;
    bool m_isKnown = true;
};

Address Split(std::string_view path) noexcept
{
    const std::size_t dot = path.find('.');
    if (dot == std::string_view::npos)
    {
        return {path};
    }
    const std::string_view suffix = path.substr(dot + 1);
    constexpr std::array<std::pair<std::string_view, Field>, 11> kFields{{{"Unit", Field::Unit},
                                                                         {"HasRange", Field::HasRange},
                                                                         {"Min", Field::Min},
                                                                         {"Max", Field::Max},
                                                                         {"DisplayName", Field::DisplayName},
                                                                         {"Tooltip", Field::Tooltip},
                                                                         {"Category", Field::Category},
                                                                         {"AddressU", Field::AddressU},
                                                                         {"AddressV", Field::AddressV},
                                                                         {"Filter", Field::Filter},
                                                                         {"TexCoord", Field::TexCoord}}};
    for (const auto& [name, field] : kFields)
    {
        if (suffix == name)
        {
            return {path.substr(0, dot), field};
        }
    }
    return {{}, Field::Value, false};
}

std::string_view KeyOf(Field field) noexcept
{
    return field == Field::DisplayName ? PropertyMetadata::kDisplayName
        : field == Field::Tooltip      ? PropertyMetadata::kTooltip
        : field == Field::Unit         ? PropertyMetadata::kUnit
                                       : PropertyMetadata::kCategory;
}

core::Metadata Named(const char* name, const char* help)
{
    core::Metadata metadata;
    metadata.emplace(std::string(PropertyMetadata::kDisplayName), std::string(name));
    metadata.emplace(std::string(PropertyMetadata::kTooltip), std::string(help));
    return metadata;
}

core::Metadata Ranged(const char* name, const char* help, double low, double high)
{
    core::Metadata metadata = Named(name, help);
    metadata.emplace(std::string(PropertyMetadata::kMin), low);
    metadata.emplace(std::string(PropertyMetadata::kMax), high);
    return metadata;
}

struct Fixed
{
    core::Metadata blendMode = Named("Blend Mode", "How the alpha is used.");
    core::Metadata twoSided = Named("Two Sided", "Drawn from both sides.");
    core::Metadata alphaCutoff = Ranged("Alpha Cutoff", "A masked material is drawn where alpha reaches it.", 0.0, 1.0);
    core::Metadata displayName = Named("Display Name", "The name that an instance shows.");
    core::Metadata tooltip = Named("Tooltip", "The help that an instance shows.");
    core::Metadata category = Named("Category", "The group of an instance where it is.");
    core::Metadata unit = Named("Unit", "Written after the value, such as m or cd.");
    core::Metadata hasRange = Named("Limited", "The value has a minimum and a maximum.");
    core::Metadata min = Named("Min", "The lowest value that an instance takes.");
    core::Metadata max = Named("Max", "The highest value that an instance takes.");
    core::Metadata addressU = Named("Address U", "What is sampled outside of [0, 1] horizontally.");
    core::Metadata addressV = Named("Address V", "What is sampled outside of [0, 1] vertically.");
    core::Metadata filter = Named("Filter", "How texels are interpolated.");
    core::Metadata texCoord = Ranged("Texture Coordinates", "The set of texture coordinates of the mesh.", 0.0, 1.0);
};

const Fixed& FixedMetadata()
{
    static const Fixed fixed;
    return fixed;
}

template <class T>
PropertyValue Make(const core::TypeRegistry& types, T value)
{
    auto owner = std::make_shared<T>(std::move(value));
    void* const pointer = owner.get();
    return {types.Find<T>(), std::move(owner), pointer};
}

template <class Source>
auto FindParameter(Source& source, std::string_view name) noexcept -> decltype(source.m_parameters.data())
{
    for (auto& parameter : source.m_parameters)
    {
        if (parameter.m_desc.m_name == name)
        {
            return &parameter;
        }
    }
    return nullptr;
}

template <class Source>
auto FindTexture(Source& source, std::string_view name) noexcept -> decltype(source.m_textures.data())
{
    for (auto& texture : source.m_textures)
    {
        if (texture.m_source.m_name == name)
        {
            return &texture;
        }
    }
    return nullptr;
}

std::string TextOf(const core::Metadata& metadata, std::string_view key)
{
    const auto found = metadata.find(key);
    const std::string* const text = found == metadata.end() ? nullptr : std::get_if<std::string>(&found->second);
    return text != nullptr ? *text : std::string();
}

// A color has no limits of its own.
bool CanLimit(const assetmeta::MaterialGraphParameter& parameter) noexcept
{
    return !parameter.m_desc.m_metadata.contains(PropertyMetadata::kColor);
}

float LimitOf(const core::Metadata& metadata, std::string_view key) noexcept
{
    const auto found = metadata.find(key);
    const double* const number = found == metadata.end() ? nullptr : std::get_if<double>(&found->second);
    return number != nullptr ? static_cast<float>(*number) : 0.0f;
}

} // namespace

MaterialGraphPropertySource::MaterialGraphPropertySource(const core::TypeRegistry& types,
                                                         assetmeta::MaterialGraphSource& source, FindPath findPath)
    : m_types(types)
    , m_source(source)
    , m_findPath(std::move(findPath))
{
}

std::vector<PropertyAddress> MaterialGraphPropertySource::GetFields(std::string_view name) const
{
    std::vector<PropertyAddress> result;
    const bool isTexture = FindTexture(m_source, name) != nullptr;
    if (!isTexture && FindParameter(m_source, name) == nullptr)
    {
        return result;
    }
    const std::string component(isTexture ? kTextures : kParameters);
    result.push_back({component, std::string(name)});
    if (isTexture)
    {
        for (const char* const suffix : {".AddressU", ".AddressV", ".Filter", ".TexCoord"})
        {
            result.push_back({component, std::string(name) + suffix});
        }
    }
    for (const char* const suffix : {".DisplayName", ".Tooltip", ".Category"})
    {
        result.push_back({component, std::string(name) + suffix});
    }
    if (const assetmeta::MaterialGraphParameter* const parameter = FindParameter(m_source, name))
    {
        result.push_back({component, std::string(name) + ".Unit"});
        if (CanLimit(*parameter))
        {
            result.push_back({component, std::string(name) + ".HasRange"});
            if (parameter->m_desc.m_metadata.contains(PropertyMetadata::kMin))
            {
                result.push_back({component, std::string(name) + ".Min"});
                result.push_back({component, std::string(name) + ".Max"});
            }
        }
    }
    return result;
}

PropertyDescription MaterialGraphPropertySource::Describe(const PropertyAddress& address) const
{
    const Fixed& fixed = FixedMetadata();
    if (address.m_component == kMaterial)
    {
        if (address.m_path == "BlendMode")
        {
            return {m_types.Find<core::MaterialBlendMode>(), &fixed.blendMode, "BlendMode"};
        }
        if (address.m_path == "TwoSided")
        {
            return {m_types.Find<bool>(), &fixed.twoSided, "TwoSided"};
        }
        if (address.m_path == "AlphaCutoff")
        {
            return {m_types.Find<float>(), &fixed.alphaCutoff, "AlphaCutoff"};
        }
        return {};
    }
    const Address split = Split(address.m_path);
    if (!split.m_isKnown)
    {
        return {};
    }
    const assetmeta::MaterialGraphParameter* const parameter =
        address.m_component == kParameters ? FindParameter(m_source, split.m_name) : nullptr;
    const assetmeta::MaterialGraphTexture* const texture =
        address.m_component == kTextures ? FindTexture(m_source, split.m_name) : nullptr;
    if (parameter == nullptr && texture == nullptr)
    {
        return {};
    }
    switch (split.m_field)
    {
    case Field::DisplayName: return {m_types.Find<std::string>(), &fixed.displayName, "DisplayName"};
    case Field::Tooltip: return {m_types.Find<std::string>(), &fixed.tooltip, "Tooltip"};
    case Field::Category: return {m_types.Find<std::string>(), &fixed.category, "Category"};
    case Field::Unit:
        return parameter ? PropertyDescription{m_types.Find<std::string>(), &fixed.unit, "Unit"}
                         : PropertyDescription{};
    case Field::HasRange:
        return parameter && CanLimit(*parameter)
            ? PropertyDescription{m_types.Find<bool>(), &fixed.hasRange, "HasRange"}
            : PropertyDescription{};
    case Field::Min:
    case Field::Max:
        if (parameter == nullptr || !parameter->m_desc.m_metadata.contains(PropertyMetadata::kMin))
        {
            return {};
        }
        return split.m_field == Field::Min ? PropertyDescription{m_types.Find<float>(), &fixed.min, "Min"}
                                           : PropertyDescription{m_types.Find<float>(), &fixed.max, "Max"};
    case Field::AddressU:
        return texture ? PropertyDescription{m_types.Find<core::MaterialAddressMode>(), &fixed.addressU, "AddressU"}
                       : PropertyDescription{};
    case Field::AddressV:
        return texture ? PropertyDescription{m_types.Find<core::MaterialAddressMode>(), &fixed.addressV, "AddressV"}
                       : PropertyDescription{};
    case Field::Filter:
        return texture ? PropertyDescription{m_types.Find<core::MaterialFilter>(), &fixed.filter, "Filter"}
                       : PropertyDescription{};
    case Field::TexCoord:
        return texture ? PropertyDescription{m_types.Find<std::uint8_t>(), &fixed.texCoord, "TexCoord"}
                       : PropertyDescription{};
    case Field::Value: break;
    }
    if (parameter != nullptr)
    {
        const core::TypeInfo* type = nullptr;
        switch (parameter->m_desc.m_type)
        {
        case core::MaterialParameterType::Float: type = m_types.Find<float>(); break;
        case core::MaterialParameterType::Float2: type = m_types.Find<glm::vec2>(); break;
        case core::MaterialParameterType::Float3: type = m_types.Find<glm::vec3>(); break;
        case core::MaterialParameterType::Float4: type = m_types.Find<glm::vec4>(); break;
        }
        return {type, &parameter->m_desc.m_metadata, parameter->m_desc.m_name};
    }
    // Of the field of an asset: what it takes, and its name.
    static const core::Metadata kTextureField = [] {
        core::Metadata metadata = Named("Texture", "The image of the material. An instance may replace it.");
        metadata.emplace(std::string(PropertyMetadata::kAssetType), std::string("Texture"));
        return metadata;
    }();
    return {m_types.Find<core::AssetId>(), &kTextureField, texture->m_source.m_name};
}

PropertyValue MaterialGraphPropertySource::Read(PropertyObject, const PropertyAddress& address) const
{
    if (!Describe(address))
    {
        return {};
    }
    if (address.m_component == kMaterial)
    {
        if (address.m_path == "BlendMode")
        {
            return Make(m_types, m_source.m_blendMode);
        }
        if (address.m_path == "TwoSided")
        {
            return Make(m_types, m_source.m_twoSided);
        }
        return Make(m_types, m_source.m_alphaCutoff);
    }
    const Address split = Split(address.m_path);
    if (address.m_component == kParameters)
    {
        const assetmeta::MaterialGraphParameter& parameter = *FindParameter(m_source, split.m_name);
        if (split.m_field == Field::HasRange)
        {
            return Make(m_types, parameter.m_desc.m_metadata.contains(PropertyMetadata::kMin));
        }
        if (split.m_field == Field::Min || split.m_field == Field::Max)
        {
            return Make(m_types, LimitOf(parameter.m_desc.m_metadata, split.m_field == Field::Min
                                                                           ? PropertyMetadata::kMin
                                                                           : PropertyMetadata::kMax));
        }
        if (split.m_field != Field::Value)
        {
            return Make(m_types, TextOf(parameter.m_desc.m_metadata, KeyOf(split.m_field)));
        }
        const std::array<float, 4>& v = parameter.m_desc.m_defaultValue;
        switch (parameter.m_desc.m_type)
        {
        case core::MaterialParameterType::Float: return Make(m_types, v[0]);
        case core::MaterialParameterType::Float2: return Make(m_types, glm::vec2(v[0], v[1]));
        case core::MaterialParameterType::Float3: return Make(m_types, glm::vec3(v[0], v[1], v[2]));
        case core::MaterialParameterType::Float4: return Make(m_types, glm::vec4(v[0], v[1], v[2], v[3]));
        }
        return {};
    }
    const assetmeta::MaterialGraphTexture& texture = *FindTexture(m_source, split.m_name);
    switch (split.m_field)
    {
    case Field::AddressU: return Make(m_types, texture.m_source.m_addressU);
    case Field::AddressV: return Make(m_types, texture.m_source.m_addressV);
    case Field::Filter: return Make(m_types, texture.m_source.m_filter);
    case Field::TexCoord: return Make(m_types, texture.m_source.m_texCoordSet);
    case Field::Value: break;
    default: return Make(m_types, TextOf(texture.m_metadata, KeyOf(split.m_field)));
    }
    const std::string& path = texture.m_source.m_path;
    if (path.empty())
    {
        return Make(m_types, core::AssetId{});
    }
    const core::AssetId id = core::AssetId::FromPath(path);
    m_paths.insert_or_assign(id.m_value, path);
    return Make(m_types, id);
}

// A value of a parameter is the default of the material: there is nothing to go back to, so there is no reset.
PropertyValue MaterialGraphPropertySource::ReadDefault(const PropertyAddress& address) const
{
    return Read({}, address);
}

PropertyWriteResult MaterialGraphPropertySource::Write(PropertyObject, const PropertyAddress& address,
                                                       const PropertyValue& value, std::uint8_t components)
{
    const PropertyDescription description = Describe(address);
    if (!description)
    {
        return PropertyWriteResult::NotFound;
    }
    if (value.m_type != description.m_type)
    {
        return PropertyWriteResult::Rejected;
    }
    if (address.m_component == kMaterial)
    {
        if (address.m_path == "BlendMode")
        {
            m_source.m_blendMode = *value.Get<core::MaterialBlendMode>();
        }
        else if (address.m_path == "TwoSided")
        {
            m_source.m_twoSided = *value.Get<bool>();
        }
        else
        {
            const float cutoff = *value.Get<float>();
            if (!std::isfinite(cutoff) || cutoff < 0.0f)
            {
                return PropertyWriteResult::Rejected;
            }
            m_source.m_alphaCutoff = cutoff + 0.0f;
        }
        return PropertyWriteResult::Success;
    }
    const Address split = Split(address.m_path);
    const auto setText = [&value, &split](core::Metadata& metadata) {
        const std::string& text = *value.Get<std::string>();
        const std::string key(KeyOf(split.m_field));
        if (text.empty())
        {
            metadata.erase(key);
        }
        else
        {
            metadata.insert_or_assign(key, text);
        }
    };
    if (address.m_component == kParameters)
    {
        assetmeta::MaterialGraphParameter& parameter = *FindParameter(m_source, split.m_name);
        core::Metadata& metadata = parameter.m_desc.m_metadata;
        if (split.m_field == Field::HasRange)
        {
            const std::string name(split.m_name);
            if (!*value.Get<bool>())
            {
                if (metadata.contains(PropertyMetadata::kMin))
                {
                    m_ranges[name] = {LimitOf(metadata, PropertyMetadata::kMin), LimitOf(metadata, PropertyMetadata::kMax)};
                    metadata.erase(std::string(PropertyMetadata::kMin));
                    metadata.erase(std::string(PropertyMetadata::kMax));
                }
            }
            else if (!metadata.contains(PropertyMetadata::kMin))
            {
                // Those that it had, as after an undo; else [0, 1] widened to the value of now.
                std::pair<float, float> range{0.0f, 1.0f};
                for (std::uint32_t i = 0; i < static_cast<std::uint32_t>(parameter.m_desc.m_type); ++i)
                {
                    range.first = std::min(range.first, parameter.m_desc.m_defaultValue[i]);
                    range.second = std::max(range.second, parameter.m_desc.m_defaultValue[i]);
                }
                if (const auto kept = m_ranges.find(name); kept != m_ranges.end())
                {
                    range = kept->second;
                }
                metadata.insert_or_assign(std::string(PropertyMetadata::kMin), static_cast<double>(range.first));
                metadata.insert_or_assign(std::string(PropertyMetadata::kMax), static_cast<double>(range.second));
            }
            return PropertyWriteResult::Success;
        }
        if (split.m_field == Field::Min || split.m_field == Field::Max)
        {
            // The value of the material stays inside.
            const bool isMin = split.m_field == Field::Min;
            const float limit = *value.Get<float>();
            if (!std::isfinite(limit))
            {
                return PropertyWriteResult::Rejected;
            }
            for (std::uint32_t i = 0; i < static_cast<std::uint32_t>(parameter.m_desc.m_type); ++i)
            {
                const float current = parameter.m_desc.m_defaultValue[i];
                if (isMin ? limit > current : limit < current)
                {
                    return PropertyWriteResult::Rejected;
                }
            }
            metadata.insert_or_assign(std::string(isMin ? PropertyMetadata::kMin : PropertyMetadata::kMax),
                                      static_cast<double>(limit + 0.0f));
            return PropertyWriteResult::Success;
        }
        if (split.m_field != Field::Value)
        {
            setText(parameter.m_desc.m_metadata);
            return PropertyWriteResult::Success;
        }
        const float* data = nullptr;
        if (const float* const one = value.Get<float>())
        {
            data = one;
        }
        else if (const glm::vec2* const two = value.Get<glm::vec2>())
        {
            data = &two->x;
        }
        else if (const glm::vec3* const three = value.Get<glm::vec3>())
        {
            data = &three->x;
        }
        else if (const glm::vec4* const four = value.Get<glm::vec4>())
        {
            data = &four->x;
        }
        const auto count = static_cast<std::uint32_t>(parameter.m_desc.m_type);
        std::array<float, 4> next = parameter.m_desc.m_defaultValue;
        for (std::uint32_t i = 0; data != nullptr && i < count; ++i)
        {
            if (count == 1 || (components & (1u << i)) != 0)
            {
                if (!std::isfinite(data[i]))
                {
                    return PropertyWriteResult::Rejected;
                }
                next[i] = data[i] + 0.0f;
            }
        }
        parameter.m_desc.m_defaultValue = next;
        return PropertyWriteResult::Success;
    }
    assetmeta::MaterialGraphTexture& texture = *FindTexture(m_source, split.m_name);
    switch (split.m_field)
    {
    case Field::AddressU: texture.m_source.m_addressU = *value.Get<core::MaterialAddressMode>(); break;
    case Field::AddressV: texture.m_source.m_addressV = *value.Get<core::MaterialAddressMode>(); break;
    case Field::Filter: texture.m_source.m_filter = *value.Get<core::MaterialFilter>(); break;
    case Field::TexCoord:
        texture.m_source.m_texCoordSet = std::min<std::uint8_t>(*value.Get<std::uint8_t>(), 1);
        break;
    case Field::Value:
    {
        const core::AssetId id = *value.Get<core::AssetId>();
        std::string path;
        if (id != core::AssetId{})
        {
            const auto known = m_paths.find(id.m_value);
            path = known != m_paths.end() ? known->second : m_findPath(id);
            if (path.empty())
            {
                return PropertyWriteResult::Rejected;
            }
        }
        texture.m_source.m_path = std::move(path);
        break;
    }
    default: setText(texture.m_metadata); break;
    }
    return PropertyWriteResult::Success;
}

bool MaterialGraphPropertySource::IsReadOnly(PropertyObject, const PropertyAddress&) const
{
    return false;
}

} // namespace reality::editor
