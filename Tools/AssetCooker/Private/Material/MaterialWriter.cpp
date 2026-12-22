#include <Material/MaterialWriter.h>

#include <Output/StringTable.h>

#include <RealityCore/Assets/AssetContainerWriter.h>
#include <RealityCore/Formats/AssetSectionRecord.h>
#include <RealityCore/Formats/CorePbrMaterial.h>
#include <RealityCore/Formats/MaterialFormat.h>
#include <RealityCore/Formats/MaterialInfo.h>
#include <RealityCore/Formats/MaterialParameter.h>
#include <RealityCore/Formats/MaterialSection.h>

#include <algorithm>
#include <cstdint>
#include <string_view>

namespace reality::cooker
{

std::vector<std::byte> MaterialWriter::Write(const ImportedMaterial& material, std::vector<Texture> textures)
{
    using core::CorePbrMaterial;
    using core::MaterialParameterType;

    struct Value
    {
        std::string_view name;
        MaterialParameterType type;
        float components[4];
    };
    std::vector<Value> values = {
        {CorePbrMaterial::kBaseColorFactor, MaterialParameterType::Float4,
         {material.baseColor[0], material.baseColor[1], material.baseColor[2], material.baseColor[3]}},
        {CorePbrMaterial::kMetallicFactor, MaterialParameterType::Float, {material.metallic, 0, 0, 0}},
        {CorePbrMaterial::kRoughnessFactor, MaterialParameterType::Float, {material.roughness, 0, 0, 0}},
        {CorePbrMaterial::kNormalScale, MaterialParameterType::Float, {material.normalScale, 0, 0, 0}},
        {CorePbrMaterial::kOcclusionStrength, MaterialParameterType::Float, {material.occlusionStrength, 0, 0, 0}},
        {CorePbrMaterial::kEmissiveFactor, MaterialParameterType::Float3,
         {material.emissive[0], material.emissive[1], material.emissive[2], 0}},
    };
    std::sort(values.begin(), values.end(), [](const Value& a, const Value& b) { return a.name < b.name; });

    StringTable strings;
    strings.Add(CorePbrMaterial::kShader);
    for (const Value& value : values)
    {
        strings.Add(value.name);
    }
    std::sort(textures.begin(), textures.end(), [](const Texture& a, const Texture& b) { return a.first < b.first; });
    for (const Texture& texture : textures)
    {
        strings.Add(texture.first);
    }
    const std::vector<std::byte> stringBytes = strings.Build();

    core::MaterialInfo info;
    info.m_shader = strings.Find(CorePbrMaterial::kShader);
    info.m_blendMode = material.blendMode;
    info.m_flags = material.twoSided ? core::MaterialInfo::kFlagTwoSided : 0;
    info.m_alphaCutoff = material.alphaCutoff;

    std::vector<core::MaterialParameter> parameters;
    for (const Value& value : values)
    {
        core::MaterialParameter parameter;
        parameter.m_name = strings.Find(value.name);
        parameter.m_type = value.type;
        std::copy(std::begin(value.components), std::end(value.components), parameter.m_value);
        parameters.push_back(parameter);
    }

    std::vector<core::MaterialTexture> records;
    for (auto& [name, record] : textures)
    {
        record.m_name = strings.Find(name);
        records.push_back(record);
    }

    constexpr std::uint32_t kRequired = core::AssetSectionRecord::kFlagRequired;
    core::AssetContainerWriter container;
    container.AddArray(static_cast<std::uint32_t>(core::MaterialSection::Info), 0, kRequired,
                       std::vector<core::MaterialInfo>{info});
    container.AddArray(static_cast<std::uint32_t>(core::MaterialSection::Parameters), 0, kRequired, parameters);
    container.AddArray(static_cast<std::uint32_t>(core::MaterialSection::Textures), 0, kRequired, records);
    container.AddArray(static_cast<std::uint32_t>(core::MaterialSection::Strings), 0, kRequired, stringBytes);
    return container.Build(core::MaterialFormat::kMagic, core::MaterialFormat::kVersion);
}

} // namespace reality::cooker
