#include <RealityEditor/Material/MaterialPropertySource.h>

#include <RealityAssetMeta/Material/MaterialSource.h>
#include <RealityCore/Formats/AssetId.h>
#include <RealityCore/Material/MaterialShaderRegistry.h>
#include <RealityCore/Math/Glm.h>
#include <RealityCore/Reflection/PropertyMetadata.h>
#include <RealityCore/Reflection/TypeRegistry.h>
#include <RealityEditor/Properties/PropertyAddress.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <optional>
#include <string_view>
#include <utility>

namespace reality::editor
{
namespace
{

using core::PropertyMetadata;

constexpr std::string_view kMaterial = "Material";
constexpr std::string_view kParameters = "Parameters";
constexpr std::string_view kTextures = "Textures";
constexpr std::string_view kOptions = "Options";

constexpr float kDefaultCutoff = 0.5f; // That of docs/formats/rmaterial.md.

// The rows of a texture besides the texture itself.
enum class Sampling
{
    None,
    AddressU,
    AddressV,
    Filter,
    TexCoord
};

struct TextureAddress
{
    std::string_view name{};
    Sampling sampling = Sampling::None;
};

TextureAddress Split(std::string_view path) noexcept
{
    const std::size_t dot = path.find('.');
    if (dot == std::string_view::npos)
    {
        return {path, Sampling::None};
    }
    const std::string_view suffix = path.substr(dot + 1);
    const Sampling sampling = suffix == "AddressU" ? Sampling::AddressU
        : suffix == "AddressV"                     ? Sampling::AddressV
        : suffix == "Filter"                       ? Sampling::Filter
        : suffix == "TexCoord"                     ? Sampling::TexCoord
                                                   : Sampling::None;
    return {sampling == Sampling::None ? std::string_view() : path.substr(0, dot), sampling};
}

core::Metadata Describe(const char* name, const char* help)
{
    core::Metadata metadata;
    metadata.emplace(std::string(PropertyMetadata::kDisplayName), std::string(name));
    metadata.emplace(std::string(PropertyMetadata::kTooltip), std::string(help));
    return metadata;
}

core::Metadata Ranged(const char* name, const char* help, double low, double high)
{
    core::Metadata metadata = Describe(name, help);
    metadata.emplace(std::string(PropertyMetadata::kMin), low);
    metadata.emplace(std::string(PropertyMetadata::kMax), high);
    return metadata;
}

struct Fixed
{
    core::Metadata shader = Describe("Shader", "The material shader: what the parameters and the textures are.");
    core::Metadata parent = Describe("Parent", "The material that this instance takes its values from.");
    core::Metadata blendMode = Describe("Blend Mode", "How the alpha is used.");
    core::Metadata twoSided = Describe("Two Sided", "Drawn from both sides.");
    core::Metadata alphaCutoff = Ranged("Alpha Cutoff", "A masked material is drawn where alpha reaches it.", 0.0, 1.0);
    core::Metadata addressU = Describe("Address U", "What is sampled outside of [0, 1] horizontally.");
    core::Metadata addressV = Describe("Address V", "What is sampled outside of [0, 1] vertically.");
    core::Metadata filter = Describe("Filter", "How texels are interpolated.");
    core::Metadata texCoord = Ranged("Texture Coordinates", "The set of texture coordinates of the mesh.", 0.0, 1.0);
};

const Fixed& FixedMetadata()
{
    static const Fixed fixed;
    return fixed;
}

template <class List>
auto Find(List& list, std::string_view name) -> decltype(list.data())
{
    const auto found = std::ranges::find_if(list, [name](const auto& item) { return item.m_name == name; });
    return found == list.end() ? nullptr : &*found;
}

template <class T>
void Erase(std::vector<T>& list, std::string_view name)
{
    std::erase_if(list, [name](const T& item) { return item.m_name == name; });
}

// Keeps the order of the shader, so that editing a value and undoing it leaves the source as it was.
template <class T, class Desc>
T& Upsert(std::vector<T>& list, const std::vector<Desc>& order, T item)
{
    if (T* const existing = Find(list, item.m_name))
    {
        *existing = std::move(item);
        return *existing;
    }
    const auto rank = [&order](std::string_view name) {
        return std::ranges::find_if(order, [name](const Desc& desc) { return desc.m_name == name; }) - order.begin();
    };
    const auto mine = rank(item.m_name);
    const auto next = std::ranges::find_if(list, [&](const T& other) { return rank(other.m_name) > mine; });
    return *list.insert(next, std::move(item));
}

template <class T>
PropertyValue Make(const core::TypeRegistry& types, T value)
{
    auto owner = std::make_shared<T>(std::move(value));
    void* const pointer = owner.get();
    return {types.Find<T>(), std::move(owner), pointer};
}

PropertyValue MakeParameter(const core::TypeRegistry& types, core::MaterialParameterType type,
                            const std::array<float, 4>& value)
{
    switch (type)
    {
    case core::MaterialParameterType::Float: return Make(types, value[0]);
    case core::MaterialParameterType::Float2: return Make(types, glm::vec2(value[0], value[1]));
    case core::MaterialParameterType::Float3: return Make(types, glm::vec3(value[0], value[1], value[2]));
    case core::MaterialParameterType::Float4: return Make(types, glm::vec4(value[0], value[1], value[2], value[3]));
    }
    return {};
}

const core::TypeInfo* TypeOfParameter(const core::TypeRegistry& types, core::MaterialParameterType type) noexcept
{
    switch (type)
    {
    case core::MaterialParameterType::Float: return types.Find<float>();
    case core::MaterialParameterType::Float2: return types.Find<glm::vec2>();
    case core::MaterialParameterType::Float3: return types.Find<glm::vec3>();
    case core::MaterialParameterType::Float4: return types.Find<glm::vec4>();
    }
    return nullptr;
}

// Finite and without -0, as the source and the format ask.
bool ReadParameter(const PropertyValue& value, core::MaterialParameterType type, std::array<float, 4>& result)
{
    result = {};
    const auto count = static_cast<std::size_t>(type);
    const float* data = nullptr;
    if (const float* const number = value.Get<float>())
    {
        data = number;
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
    if (data == nullptr)
    {
        return false;
    }
    for (std::size_t i = 0; i < count; ++i)
    {
        if (!std::isfinite(data[i]))
        {
            return false;
        }
        result[i] = data[i] + 0.0f;
    }
    return true;
}

bool IsDefaultSampling(const assetmeta::MaterialSourceTexture& texture) noexcept
{
    const assetmeta::MaterialSourceTexture standard;
    return texture.m_addressU == standard.m_addressU && texture.m_addressV == standard.m_addressV
        && texture.m_filter == standard.m_filter && texture.m_texCoordSet == standard.m_texCoordSet;
}

assetmeta::MaterialSourceTexture FromDescription(const assetmeta::MaterialDescription::Texture& texture,
                                                 std::string path)
{
    return {texture.m_name,   std::move(path),    texture.m_addressU,
            texture.m_addressV, texture.m_filter, texture.m_texCoordSet};
}

// What a texture is without the source: that of the parent, or nothing.
assetmeta::MaterialSourceTexture Inherited(const MaterialPropertySource::Inheritance& inheritance,
                                           const MaterialPropertySource::FindPath& findPath, std::string_view name)
{
    if (const auto* const parent = Find(inheritance.m_parent.m_textures, name))
    {
        return FromDescription(*parent, findPath(parent->m_texture));
    }
    assetmeta::MaterialSourceTexture none;
    none.m_name = name;
    return none;
}

PropertyValue MakeSampling(const core::TypeRegistry& types, const assetmeta::MaterialSourceTexture& texture,
                           Sampling sampling)
{
    switch (sampling)
    {
    case Sampling::AddressU: return Make(types, texture.m_addressU);
    case Sampling::AddressV: return Make(types, texture.m_addressV);
    case Sampling::Filter: return Make(types, texture.m_filter);
    case Sampling::TexCoord: return Make(types, texture.m_texCoordSet);
    case Sampling::None: break;
    }
    return {};
}

std::array<float, 4> ParameterDefault(const MaterialPropertySource::Inheritance& inheritance,
                                      const core::MaterialParameterDesc& desc)
{
    const auto* const parent = Find(inheritance.m_parent.m_parameters, desc.m_name);
    return parent != nullptr ? parent->m_value : desc.m_defaultValue;
}

std::uint32_t OptionDefault(const MaterialPropertySource::Inheritance& inheritance,
                            const core::MaterialOptionDesc& desc)
{
    const auto* const parent = Find(inheritance.m_parent.m_options, desc.m_name);
    return parent != nullptr ? parent->m_value : desc.m_defaultValue;
}

PropertyValue MakeOption(const core::TypeRegistry& types, const core::MaterialOptionDesc& desc, std::uint32_t value)
{
    return desc.m_valueCount == 2 ? Make(types, value != 0) : Make(types, value);
}

} // namespace

MaterialPropertySource::MaterialPropertySource(const core::TypeRegistry& types, assetmeta::MaterialSource& source,
                                               const Inheritance& inheritance, FindPath findPath)
    : m_types(types)
    , m_source(source)
    , m_inheritance(inheritance)
    , m_findPath(std::move(findPath))
{
}

std::vector<PropertyAddress> MaterialPropertySource::GetParameters() const
{
    std::vector<PropertyAddress> result;
    if (m_inheritance.m_shader != nullptr)
    {
        for (const core::MaterialParameterDesc& desc : m_inheritance.m_shader->m_parameters)
        {
            result.push_back({std::string(kParameters), desc.m_name});
        }
    }
    return result;
}

std::vector<PropertyAddress> MaterialPropertySource::GetTextures() const
{
    std::vector<PropertyAddress> result;
    if (m_inheritance.m_shader != nullptr)
    {
        for (const core::MaterialTextureDesc& desc : m_inheritance.m_shader->m_textures)
        {
            result.push_back({std::string(kTextures), desc.m_name});
        }
    }
    return result;
}

std::vector<PropertyAddress> MaterialPropertySource::GetOptions() const
{
    std::vector<PropertyAddress> result;
    if (m_inheritance.m_shader != nullptr)
    {
        for (const core::MaterialOptionDesc& desc : m_inheritance.m_shader->m_options)
        {
            result.push_back({std::string(kOptions), desc.m_name});
        }
    }
    return result;
}

PropertyDescription MaterialPropertySource::Describe(const PropertyAddress& address) const
{
    const Fixed& fixed = FixedMetadata();
    if (address.m_component == kMaterial)
    {
        const std::string_view path = address.m_path;
        if (path == "Shader" && !m_source.m_isInstance)
        {
            return {m_types.Find<std::string>(), &fixed.shader, "Shader"};
        }
        if (path == "Parent" && m_source.m_isInstance)
        {
            return {m_types.Find<core::AssetId>(), &fixed.parent, "Parent"};
        }
        if (path == "BlendMode")
        {
            return {m_types.Find<core::MaterialBlendMode>(), &fixed.blendMode, "BlendMode"};
        }
        if (path == "TwoSided")
        {
            return {m_types.Find<bool>(), &fixed.twoSided, "TwoSided"};
        }
        if (path == "AlphaCutoff")
        {
            return {m_types.Find<float>(), &fixed.alphaCutoff, "AlphaCutoff"};
        }
        return {};
    }
    const core::MaterialShaderDesc* const shader = m_inheritance.m_shader;
    if (shader == nullptr)
    {
        return {};
    }
    if (address.m_component == kParameters)
    {
        const auto* const desc = Find(shader->m_parameters, address.m_path);
        return desc == nullptr ? PropertyDescription{}
                               : PropertyDescription{TypeOfParameter(m_types, desc->m_type), &desc->m_metadata,
                                                     desc->m_name};
    }
    if (address.m_component == kTextures)
    {
        const TextureAddress texture = Split(address.m_path);
        const auto* const desc = Find(shader->m_textures, texture.name);
        if (desc == nullptr)
        {
            return {};
        }
        switch (texture.sampling)
        {
        case Sampling::AddressU:
            return {m_types.Find<core::MaterialAddressMode>(), &fixed.addressU, "AddressU"};
        case Sampling::AddressV:
            return {m_types.Find<core::MaterialAddressMode>(), &fixed.addressV, "AddressV"};
        case Sampling::Filter: return {m_types.Find<core::MaterialFilter>(), &fixed.filter, "Filter"};
        case Sampling::TexCoord: return {m_types.Find<std::uint8_t>(), &fixed.texCoord, "TexCoord"};
        case Sampling::None: break;
        }
        auto found = m_textureMetadata.find(desc);
        if (found == m_textureMetadata.end())
        {
            core::Metadata metadata = desc->m_metadata;
            metadata.insert_or_assign(std::string(PropertyMetadata::kAssetType), std::string("Texture"));
            found = m_textureMetadata.emplace(desc, std::move(metadata)).first;
        }
        return {m_types.Find<core::AssetId>(), &found->second, desc->m_name};
    }
    if (address.m_component == kOptions)
    {
        const auto* const desc = Find(shader->m_options, address.m_path);
        if (desc == nullptr)
        {
            return {};
        }
        return {desc->m_valueCount == 2 ? m_types.Find<bool>() : m_types.Find<std::uint32_t>(), &desc->m_metadata,
                desc->m_name};
    }
    return {};
}

PropertyValue MaterialPropertySource::Read(PropertyObject, const PropertyAddress& address) const
{
    if (!Describe(address))
    {
        return {};
    }
    const bool isInstance = m_source.m_isInstance;
    const assetmeta::MaterialDescription& parent = m_inheritance.m_parent;
    if (address.m_component == kMaterial)
    {
        if (address.m_path == "Shader")
        {
            return Make(m_types, m_source.m_shader);
        }
        if (address.m_path == "Parent")
        {
            std::string_view path = m_source.m_parent;
            return Make(m_types, path.empty() ? core::AssetId{} : core::AssetId::FromPath(path));
        }
        if (address.m_path == "BlendMode")
        {
            return Make(m_types, isInstance ? parent.m_blendMode : m_source.m_blendMode);
        }
        if (address.m_path == "TwoSided")
        {
            return Make(m_types, isInstance ? parent.m_twoSided : m_source.m_twoSided);
        }
        return Make(m_types, m_source.m_alphaCutoff.value_or(isInstance ? parent.m_alphaCutoff : kDefaultCutoff));
    }
    const core::MaterialShaderDesc& shader = *m_inheritance.m_shader;
    if (address.m_component == kParameters)
    {
        const auto& desc = *Find(shader.m_parameters, address.m_path);
        const auto* const own = Find(m_source.m_parameters, desc.m_name);
        return MakeParameter(m_types, desc.m_type,
                             own != nullptr ? own->m_value : ParameterDefault(m_inheritance, desc));
    }
    if (address.m_component == kOptions)
    {
        const auto& desc = *Find(shader.m_options, address.m_path);
        const auto* const own = Find(m_source.m_options, desc.m_name);
        return MakeOption(m_types, desc,
                          own != nullptr && !isInstance ? own->m_value : OptionDefault(m_inheritance, desc));
    }
    const TextureAddress texture = Split(address.m_path);
    const auto* const own = Find(m_source.m_textures, texture.name);
    const assetmeta::MaterialSourceTexture value =
        own != nullptr ? *own : Inherited(m_inheritance, m_findPath, texture.name);
    if (texture.sampling != Sampling::None)
    {
        return MakeSampling(m_types, value, texture.sampling);
    }
    if (value.m_path.empty())
    {
        return Make(m_types, core::AssetId{});
    }
    const core::AssetId id = core::AssetId::FromPath(value.m_path);
    m_paths.insert_or_assign(id.m_value, value.m_path);
    return Make(m_types, id);
}

PropertyValue MaterialPropertySource::ReadDefault(const PropertyAddress& address) const
{
    if (!Describe(address))
    {
        return {};
    }
    const bool isInstance = m_source.m_isInstance;
    const assetmeta::MaterialDescription& parent = m_inheritance.m_parent;
    if (address.m_component == kMaterial)
    {
        if (address.m_path == "BlendMode")
        {
            return Make(m_types, isInstance ? parent.m_blendMode : core::MaterialBlendMode::Opaque);
        }
        if (address.m_path == "TwoSided")
        {
            return Make(m_types, isInstance && parent.m_twoSided);
        }
        if (address.m_path == "AlphaCutoff")
        {
            return Make(m_types, isInstance ? parent.m_alphaCutoff : kDefaultCutoff);
        }
        return Read({}, address); // A shader or a parent has none.
    }
    const core::MaterialShaderDesc& shader = *m_inheritance.m_shader;
    if (address.m_component == kParameters)
    {
        const auto& desc = *Find(shader.m_parameters, address.m_path);
        return MakeParameter(m_types, desc.m_type, ParameterDefault(m_inheritance, desc));
    }
    if (address.m_component == kOptions)
    {
        const auto& desc = *Find(shader.m_options, address.m_path);
        return MakeOption(m_types, desc, OptionDefault(m_inheritance, desc));
    }
    const TextureAddress texture = Split(address.m_path);
    const assetmeta::MaterialSourceTexture value = Inherited(m_inheritance, m_findPath, texture.name);
    if (texture.sampling != Sampling::None)
    {
        return MakeSampling(m_types, value, texture.sampling);
    }
    return Make(m_types, value.m_path.empty() ? core::AssetId{} : core::AssetId::FromPath(value.m_path));
}

PropertyWriteResult MaterialPropertySource::Write(PropertyObject object, const PropertyAddress& address,
                                                  const PropertyValue& value, std::uint8_t components)
{
    const PropertyDescription description = Describe(address);
    if (!description)
    {
        return PropertyWriteResult::NotFound;
    }
    if (IsReadOnly(object, address))
    {
        return PropertyWriteResult::ReadOnly;
    }
    if (value.m_type != description.m_type)
    {
        return PropertyWriteResult::Rejected;
    }
    const bool isInstance = m_source.m_isInstance;
    if (address.m_component == kMaterial)
    {
        if (address.m_path == "Shader")
        {
            m_source.m_shader = *value.Get<std::string>();
        }
        else if (address.m_path == "Parent")
        {
            std::string path = m_findPath(*value.Get<core::AssetId>());
            if (path.empty())
            {
                return PropertyWriteResult::Rejected;
            }
            m_source.m_parent = std::move(path);
        }
        else if (address.m_path == "BlendMode")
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
            if (!isInstance && cutoff == kDefaultCutoff)
            {
                m_source.m_alphaCutoff.reset();
            }
            else
            {
                m_source.m_alphaCutoff = cutoff + 0.0f;
            }
        }
        return PropertyWriteResult::Success;
    }
    const core::MaterialShaderDesc& shader = *m_inheritance.m_shader;
    if (address.m_component == kParameters)
    {
        const auto& desc = *Find(shader.m_parameters, address.m_path);
        std::array<float, 4> numbers{};
        if (!ReadParameter(value, desc.m_type, numbers))
        {
            return PropertyWriteResult::Rejected;
        }
        // Only the components of the mask.
        const auto count = static_cast<std::uint32_t>(desc.m_type);
        const auto* const own = Find(m_source.m_parameters, desc.m_name);
        const std::array<float, 4> current = own != nullptr ? own->m_value : ParameterDefault(m_inheritance, desc);
        for (std::uint32_t i = 0; count > 1 && i < count; ++i)
        {
            if ((components & (1u << i)) == 0)
            {
                numbers[i] = current[i];
            }
        }
        if (!isInstance && numbers == desc.m_defaultValue)
        {
            Erase(m_source.m_parameters, desc.m_name);
        }
        else
        {
            static_cast<void>(Upsert(m_source.m_parameters, shader.m_parameters, {desc.m_name, numbers, count}));
        }
        return PropertyWriteResult::Success;
    }
    if (address.m_component == kOptions)
    {
        const auto& desc = *Find(shader.m_options, address.m_path);
        const std::uint32_t number = desc.m_valueCount == 2
            ? (*value.Get<bool>() ? 1u : 0u)
            : std::min(*value.Get<std::uint32_t>(), desc.m_valueCount - 1);
        if (number == desc.m_defaultValue)
        {
            Erase(m_source.m_options, desc.m_name);
        }
        else
        {
            static_cast<void>(Upsert(m_source.m_options, shader.m_options, {desc.m_name, number}));
        }
        return PropertyWriteResult::Success;
    }
    const TextureAddress texture = Split(address.m_path);
    const auto* const own = Find(m_source.m_textures, texture.name);
    assetmeta::MaterialSourceTexture next = own != nullptr ? *own : Inherited(m_inheritance, m_findPath, texture.name);
    switch (texture.sampling)
    {
    case Sampling::AddressU: next.m_addressU = *value.Get<core::MaterialAddressMode>(); break;
    case Sampling::AddressV: next.m_addressV = *value.Get<core::MaterialAddressMode>(); break;
    case Sampling::Filter: next.m_filter = *value.Get<core::MaterialFilter>(); break;
    case Sampling::TexCoord: next.m_texCoordSet = std::min<std::uint8_t>(*value.Get<std::uint8_t>(), 1); break;
    case Sampling::None:
    {
        const core::AssetId id = *value.Get<core::AssetId>();
        next.m_path.clear();
        if (id != core::AssetId{})
        {
            const auto known = m_paths.find(id.m_value);
            next.m_path = known != m_paths.end() ? known->second : m_findPath(id);
            if (next.m_path.empty())
            {
                return PropertyWriteResult::Rejected;
            }
        }
        const auto removed = m_removed.find(next.m_name);
        if (removed != m_removed.end() && removed->second.m_path == next.m_path)
        {
            next = removed->second; // Undoing the removal of the override.
            m_removed.erase(removed);
        }
        break;
    }
    }
    // Without a texture and with the default sampling a master says nothing. An override stays, also if it is empty.
    if (!isInstance && next.m_path.empty() && IsDefaultSampling(next))
    {
        Erase(m_source.m_textures, next.m_name);
    }
    else
    {
        static_cast<void>(Upsert(m_source.m_textures, shader.m_textures, std::move(next)));
    }
    return PropertyWriteResult::Success;
}

bool MaterialPropertySource::IsReadOnly(PropertyObject object, const PropertyAddress& address) const
{
    if (!m_source.m_isInstance)
    {
        // The sampling of no texture means nothing.
        if (address.m_component == kTextures && Split(address.m_path).sampling != Sampling::None)
        {
            const auto* const own = Find(m_source.m_textures, Split(address.m_path).name);
            return own == nullptr || own->m_path.empty();
        }
        return false;
    }
    if (address.m_component == kMaterial)
    {
        if (address.m_path == "AlphaCutoff")
        {
            return !m_source.m_alphaCutoff;
        }
        return address.m_path != "Parent";
    }
    if (address.m_component == kOptions)
    {
        return true;
    }
    const PropertyAddress whole{address.m_component, std::string(address.m_path.substr(0, address.m_path.find('.')))};
    return !IsOverridden(object, whole);
}

bool MaterialPropertySource::CanOverride(PropertyObject, const PropertyAddress& address) const
{
    if (!m_source.m_isInstance)
    {
        return false;
    }
    if (address.m_component == kMaterial)
    {
        return address.m_path == "AlphaCutoff";
    }
    return (address.m_component == kParameters || address.m_component == kTextures)
        && address.m_path.find('.') == std::string::npos && static_cast<bool>(Describe(address));
}

bool MaterialPropertySource::IsOverridden(PropertyObject, const PropertyAddress& address) const
{
    if (address.m_component == kMaterial)
    {
        return address.m_path == "AlphaCutoff" && m_source.m_alphaCutoff.has_value();
    }
    if (address.m_component == kParameters)
    {
        return Find(m_source.m_parameters, address.m_path) != nullptr;
    }
    return address.m_component == kTextures && Find(m_source.m_textures, address.m_path) != nullptr;
}

void MaterialPropertySource::SetOverridden(PropertyObject object, const PropertyAddress& address, bool isOverridden)
{
    if (!CanOverride(object, address) || IsOverridden(object, address) == isOverridden)
    {
        return;
    }
    if (address.m_component == kMaterial)
    {
        if (isOverridden)
        {
            m_source.m_alphaCutoff = m_inheritance.m_parent.m_alphaCutoff;
        }
        else
        {
            m_source.m_alphaCutoff.reset();
        }
        return;
    }
    const core::MaterialShaderDesc& shader = *m_inheritance.m_shader;
    if (address.m_component == kParameters)
    {
        const auto& desc = *Find(shader.m_parameters, address.m_path);
        if (isOverridden)
        {
            static_cast<void>(Upsert(m_source.m_parameters, shader.m_parameters,
                                     {desc.m_name, ParameterDefault(m_inheritance, desc),
                                      static_cast<std::uint32_t>(desc.m_type)}));
        }
        else
        {
            Erase(m_source.m_parameters, desc.m_name);
        }
        return;
    }
    if (isOverridden)
    {
        static_cast<void>(Upsert(m_source.m_textures, shader.m_textures,
                                 Inherited(m_inheritance, m_findPath, address.m_path)));
    }
    else
    {
        const assetmeta::MaterialSourceTexture& own = *Find(m_source.m_textures, address.m_path);
        m_removed.insert_or_assign(own.m_name, own);
        Erase(m_source.m_textures, address.m_path);
    }
}

std::string MaterialPropertySource::GetOrigin(PropertyObject object, const PropertyAddress& address) const
{
    if (!m_source.m_isInstance || IsOverridden(object, address))
    {
        return {};
    }
    const assetmeta::MaterialDescription& parent = m_inheritance.m_parent;
    const bool isOfParent = address.m_component == kParameters ? Find(parent.m_parameters, address.m_path) != nullptr
        : address.m_component == kTextures                     ? Find(parent.m_textures, address.m_path) != nullptr
                                                               : true;
    return isOfParent ? "From " + m_inheritance.m_parentName : std::string("Default of the shader");
}

} // namespace reality::editor
