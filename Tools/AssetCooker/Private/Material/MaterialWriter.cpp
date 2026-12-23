#include <Material/MaterialWriter.h>

#include <Output/StringTable.h>

#include <RealityCore/Assets/AssetContainerWriter.h>
#include <RealityCore/Formats/AssetSectionRecord.h>
#include <RealityCore/Formats/MaterialFormat.h>
#include <RealityCore/Formats/MaterialInfo.h>
#include <RealityCore/Formats/MaterialOption.h>
#include <RealityCore/Formats/MaterialParameter.h>
#include <RealityCore/Formats/MaterialSection.h>

#include <algorithm>
#include <cstdint>

namespace reality::cooker
{

std::vector<std::byte> MaterialWriter::Write(const MaterialDescription& material, std::vector<Texture> textures)
{
    std::vector<MaterialParameterValue> values = material.parameters;
    std::vector<MaterialOptionValue> choices = material.options;
    const auto byName = [](const auto& a, const auto& b) { return a.name < b.name; };
    std::sort(values.begin(), values.end(), byName);
    std::sort(choices.begin(), choices.end(), byName);
    std::sort(textures.begin(), textures.end(), [](const Texture& a, const Texture& b) { return a.first < b.first; });

    StringTable strings;
    strings.Add(material.shader);
    for (const MaterialParameterValue& value : values)
    {
        strings.Add(value.name);
    }
    for (const Texture& texture : textures)
    {
        strings.Add(texture.first);
    }
    for (const MaterialOptionValue& choice : choices)
    {
        strings.Add(choice.name);
    }
    const std::vector<std::byte> stringBytes = strings.Build();

    core::MaterialInfo info;
    info.m_shader = strings.Find(material.shader);
    info.m_blendMode = material.blendMode;
    info.m_flags = material.twoSided ? core::MaterialInfo::kFlagTwoSided : 0;
    info.m_alphaCutoff = material.alphaCutoff;

    std::vector<core::MaterialParameter> parameters;
    for (const MaterialParameterValue& value : values)
    {
        core::MaterialParameter parameter;
        parameter.m_name = strings.Find(value.name);
        parameter.m_type = value.type;
        std::copy(value.value.begin(), value.value.end(), parameter.m_value);
        parameters.push_back(parameter);
    }

    std::vector<core::MaterialTexture> records;
    for (auto& [name, record] : textures)
    {
        record.m_name = strings.Find(name);
        records.push_back(record);
    }

    std::vector<core::MaterialOption> options;
    for (const MaterialOptionValue& choice : choices)
    {
        core::MaterialOption option;
        option.m_name = strings.Find(choice.name);
        option.m_value = choice.value;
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
    if (material.parent != core::AssetId{})
    {
        add(core::MaterialSection::Parent, std::vector<core::AssetId>{material.parent});
    }
    add(core::MaterialSection::Options, options);
    return container.Build(core::MaterialFormat::kMagic, core::MaterialFormat::kVersion);
}

} // namespace reality::cooker
