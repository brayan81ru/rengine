#include <RealityAssetMeta/Material/MaterialWriter.h>

#include <RealityAssetMeta/StringTable.h>

#include <RealityCore/Assets/AssetContainerWriter.h>
#include <RealityCore/Assets/MaterialView.h>
#include <RealityCore/Formats/AssetSectionRecord.h>
#include <RealityCore/Formats/MaterialFormat.h>
#include <RealityCore/Formats/MaterialInfo.h>
#include <RealityCore/Formats/MaterialOption.h>
#include <RealityCore/Formats/MaterialParameter.h>
#include <RealityCore/Formats/MaterialSection.h>
#include <RealityCore/Formats/MaterialTexture.h>

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <string>

namespace reality::assetmeta
{

std::vector<std::byte> MaterialWriter::Write(const MaterialDescription& material)
{
    std::vector<MaterialDescription::Parameter> values = material.m_parameters;
    std::vector<MaterialDescription::Texture> bound = material.m_textures;
    std::vector<MaterialSourceOption> choices = material.m_options;
    const auto byName = [](const auto& a, const auto& b) { return a.m_name < b.m_name; };
    std::sort(values.begin(), values.end(), byName);
    std::sort(bound.begin(), bound.end(), byName);
    std::sort(choices.begin(), choices.end(), byName);

    StringTable strings;
    strings.Add(material.m_shader);
    for (const auto& value : values)
    {
        strings.Add(value.m_name);
    }
    for (const auto& texture : bound)
    {
        strings.Add(texture.m_name);
    }
    for (const auto& choice : choices)
    {
        strings.Add(choice.m_name);
    }
    const std::vector<std::byte> stringBytes = strings.Build();

    core::MaterialInfo info;
    info.m_shader = strings.Find(material.m_shader);
    info.m_blendMode = material.m_blendMode;
    info.m_flags = material.m_twoSided ? core::MaterialInfo::kFlagTwoSided : 0;
    info.m_alphaCutoff = material.m_alphaCutoff;

    std::vector<core::MaterialParameter> parameters;
    for (const auto& value : values)
    {
        core::MaterialParameter parameter;
        parameter.m_name = strings.Find(value.m_name);
        parameter.m_type = value.m_type;
        std::copy(value.m_value.begin(), value.m_value.end(), parameter.m_value);
        parameters.push_back(parameter);
    }

    std::vector<core::MaterialTexture> records;
    for (const auto& texture : bound)
    {
        core::MaterialTexture record;
        record.m_texture = texture.m_texture;
        record.m_name = strings.Find(texture.m_name);
        record.m_addressU = texture.m_addressU;
        record.m_addressV = texture.m_addressV;
        record.m_filter = texture.m_filter;
        record.m_texCoordSet = texture.m_texCoordSet;
        records.push_back(record);
    }

    std::vector<core::MaterialOption> options;
    for (const auto& choice : choices)
    {
        core::MaterialOption option;
        option.m_name = strings.Find(choice.m_name);
        option.m_value = choice.m_value;
        options.push_back(option);
    }

    constexpr std::uint32_t kRequired = core::AssetSectionRecord::kFlagRequired;
    core::AssetContainerWriter container;
    const auto add = [&container](core::MaterialSection section, const auto& elements) {
        container.AddArray(static_cast<std::uint32_t>(section), 0, kRequired, elements);
    };
    add(core::MaterialSection::Info, std::vector<core::MaterialInfo>{info});
    add(core::MaterialSection::Parameters, parameters);
    add(core::MaterialSection::Textures, records);
    add(core::MaterialSection::Strings, stringBytes);
    if (material.m_parent != core::AssetId{})
    {
        add(core::MaterialSection::Parent, std::vector<core::AssetId>{material.m_parent});
    }
    add(core::MaterialSection::Options, options);
    return container.Build(core::MaterialFormat::kMagic, core::MaterialFormat::kVersion);
}

MaterialDescription MaterialWriter::Read(const core::MaterialView& material)
{
    MaterialDescription description;
    description.m_shader = material.GetShader();
    description.m_blendMode = material.GetInfo().m_blendMode;
    description.m_twoSided = (material.GetInfo().m_flags & core::MaterialInfo::kFlagTwoSided) != 0;
    description.m_alphaCutoff = material.GetInfo().m_alphaCutoff;
    description.m_parent = material.GetParent();
    for (const core::MaterialParameter& parameter : material.GetParameters())
    {
        MaterialDescription::Parameter value;
        value.m_name = material.GetString(parameter.m_name);
        value.m_type = parameter.m_type;
        std::copy(std::begin(parameter.m_value), std::end(parameter.m_value), value.m_value.begin());
        description.m_parameters.push_back(std::move(value));
    }
    for (const core::MaterialTexture& texture : material.GetTextures())
    {
        description.m_textures.push_back({std::string(material.GetString(texture.m_name)), texture.m_texture,
                                          texture.m_addressU, texture.m_addressV, texture.m_filter,
                                          texture.m_texCoordSet});
    }
    for (const core::MaterialOption& option : material.GetOptions())
    {
        description.m_options.push_back({std::string(material.GetString(option.m_name)), option.m_value});
    }
    return description;
}

} // namespace reality::assetmeta
