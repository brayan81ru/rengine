#include <RealityCore/Assets/MaterialView.h>

#include <RealityCore/Assets/AssetContainer.h>
#include <RealityCore/Formats/MaterialFormat.h>
#include <RealityCore/Formats/MaterialSection.h>

#include <algorithm>
#include <array>
#include <cmath>

namespace reality::core
{
namespace
{

constexpr std::array kRules{
    AssetSectionRule{static_cast<std::uint32_t>(MaterialSection::Info), sizeof(MaterialInfo), 1},
    AssetSectionRule{static_cast<std::uint32_t>(MaterialSection::Parameters), sizeof(MaterialParameter), 1},
    AssetSectionRule{static_cast<std::uint32_t>(MaterialSection::Textures), sizeof(MaterialTexture), 1},
    AssetSectionRule{static_cast<std::uint32_t>(MaterialSection::Strings), 1, 1},
    AssetSectionRule{static_cast<std::uint32_t>(MaterialSection::Parent), sizeof(AssetId), 1},
    AssetSectionRule{static_cast<std::uint32_t>(MaterialSection::Options), sizeof(MaterialOption), 1},
};

// Parameters, textures and options: names that are not empty, in strict byte order.
template <class T>
bool AreNamesValid(std::span<const T> elements, const AssetStrings& strings) noexcept
{
    std::string_view previous;
    for (const T& element : elements)
    {
        if (!strings.IsValid(element.m_name))
        {
            return false;
        }
        const std::string_view name = strings.Get(element.m_name);
        if (name <= previous) // Also an empty name.
        {
            return false;
        }
        previous = name;
    }
    return true;
}

AssetReadResult CheckParameter(const MaterialParameter& parameter) noexcept
{
    const auto type = static_cast<std::uint32_t>(parameter.m_type);
    if (type < static_cast<std::uint32_t>(MaterialParameterType::Float) ||
        type > static_cast<std::uint32_t>(MaterialParameterType::Float4))
    {
        return AssetReadResult::UnsupportedFeature;
    }
    for (std::uint32_t i = 0; i < 4; ++i)
    {
        // The value of the type is its number of components.
        const float value = parameter.m_value[i];
        if (!std::isfinite(value) || (i >= type && value != 0.0f))
        {
            return AssetReadResult::Corrupt;
        }
    }
    return AssetReadResult::Success;
}

bool IsValidTexture(const MaterialTexture& texture) noexcept
{
    return texture.m_texture != AssetId{} && texture.m_addressU <= MaterialAddressMode::ClampToEdge &&
           texture.m_addressV <= MaterialAddressMode::ClampToEdge && texture.m_filter <= MaterialFilter::Nearest &&
           texture.m_texCoordSet <= 1;
}

template <class T>
const T* FindByName(std::span<const T> elements, const AssetStrings& strings, std::string_view name) noexcept
{
    const auto found = std::lower_bound(elements.begin(), elements.end(), name,
                                        [&strings](const T& element, std::string_view key) {
                                            return strings.Get(element.m_name) < key;
                                        });
    return found != elements.end() && strings.Get(found->m_name) == name ? &*found : nullptr;
}

} // namespace

AssetReadResult MaterialView::Open(std::span<const std::byte> file, MaterialView& view) noexcept
{
    AssetContainer container;
    const AssetReadResult result =
        AssetContainer::Open(file, MaterialFormat::kMagic, MaterialFormat::kVersion, kRules, container);
    if (result != AssetReadResult::Success)
    {
        return result;
    }

    const auto info = container.GetArray<MaterialInfo>(MaterialSection::Info);
    if (info.size() != 1)
    {
        return AssetReadResult::Corrupt;
    }
    MaterialView opened;
    opened.m_info = info.front();
    opened.m_parameters = container.GetArray<MaterialParameter>(MaterialSection::Parameters);
    opened.m_textures = container.GetArray<MaterialTexture>(MaterialSection::Textures);
    opened.m_options = container.GetArray<MaterialOption>(MaterialSection::Options);
    opened.m_strings = AssetStrings(container.GetArray<std::byte>(MaterialSection::Strings));

    // A section is never empty: an absent one is the only way to have no elements.
    const auto parent = container.GetArray<AssetId>(MaterialSection::Parent);
    if (!parent.empty())
    {
        // An instance cannot change anything static.
        if (parent.size() != 1 || parent.front() == AssetId{} || !opened.m_options.empty())
        {
            return AssetReadResult::Corrupt;
        }
        opened.m_parent = parent.front();
    }

    const MaterialInfo& material = opened.m_info;
    if (material.m_shader.m_size == 0 || !opened.m_strings.IsValid(material.m_shader))
    {
        return AssetReadResult::Corrupt;
    }
    if (material.m_blendMode > MaterialBlendMode::Blend || (material.m_flags & ~MaterialInfo::kKnownFlags) != 0)
    {
        return AssetReadResult::UnsupportedFeature;
    }
    if (!std::isfinite(material.m_alphaCutoff) || material.m_alphaCutoff < 0.0f)
    {
        return AssetReadResult::Corrupt;
    }
    for (const MaterialParameter& parameter : opened.m_parameters)
    {
        if (const AssetReadResult checked = CheckParameter(parameter); checked != AssetReadResult::Success)
        {
            return checked;
        }
    }
    if (!AreNamesValid(opened.m_parameters, opened.m_strings) || !AreNamesValid(opened.m_textures, opened.m_strings) ||
        !AreNamesValid(opened.m_options, opened.m_strings) ||
        !std::all_of(opened.m_textures.begin(), opened.m_textures.end(), IsValidTexture))
    {
        return AssetReadResult::Corrupt;
    }

    view = opened;
    return AssetReadResult::Success;
}

const MaterialParameter* MaterialView::FindParameter(std::string_view name) const noexcept
{
    return FindByName(m_parameters, m_strings, name);
}

const MaterialTexture* MaterialView::FindTexture(std::string_view name) const noexcept
{
    return FindByName(m_textures, m_strings, name);
}

const MaterialOption* MaterialView::FindOption(std::string_view name) const noexcept
{
    return FindByName(m_options, m_strings, name);
}

} // namespace reality::core
