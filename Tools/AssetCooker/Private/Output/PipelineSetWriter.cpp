#include <Output/PipelineSetWriter.h>


#include <RealityAssetMeta/StringTable.h>

#include <RealityCore/Assets/AssetContainerWriter.h>
#include <RealityCore/Formats/AssetSectionRecord.h>
#include <RealityCore/Formats/MaterialOption.h>
#include <RealityCore/Formats/PipelineSetFormat.h>
#include <RealityCore/Formats/PipelineSetProgram.h>
#include <RealityCore/Formats/PipelineSetSection.h>

#include <cstdint>

namespace reality::cooker
{

std::vector<std::byte> PipelineSetWriter::Write(std::span<const core::MaterialProgramRef> programs)
{
    assetmeta::StringTable strings;
    for (const core::MaterialProgramRef& program : programs)
    {
        strings.Add(program.m_shader);
        for (const auto& [name, value] : program.m_options)
        {
            strings.Add(name);
        }
    }
    const std::vector<std::byte> stringBytes = strings.Build();

    std::vector<core::PipelineSetProgram> records;
    std::vector<core::MaterialOption> options;
    for (const core::MaterialProgramRef& program : programs)
    {
        core::PipelineSetProgram record;
        record.m_shader = strings.Find(program.m_shader);
        record.m_firstOption = static_cast<std::uint32_t>(options.size());
        record.m_optionCount = static_cast<std::uint32_t>(program.m_options.size());
        records.push_back(record);
        for (const auto& [name, value] : program.m_options) // A std::map: by name, in byte order.
        {
            core::MaterialOption option;
            option.m_name = strings.Find(name);
            option.m_value = value;
            options.push_back(option);
        }
    }

    constexpr std::uint32_t kRequired = core::AssetSectionRecord::kFlagRequired;
    core::AssetContainerWriter container;
    container.AddArray(static_cast<std::uint32_t>(core::PipelineSetSection::Programs), 0, kRequired, records);
    container.AddArray(static_cast<std::uint32_t>(core::PipelineSetSection::Options), 0, kRequired, options);
    container.AddArray(static_cast<std::uint32_t>(core::PipelineSetSection::Strings), 0, kRequired, stringBytes);
    return container.Build(core::PipelineSetFormat::kMagic, core::PipelineSetFormat::kVersion);
}

} // namespace reality::cooker
