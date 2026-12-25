#include <RealityCore/Assets/PipelineSetView.h>

#include <RealityCore/Assets/AssetContainer.h>
#include <RealityCore/Formats/PipelineSetFormat.h>
#include <RealityCore/Formats/PipelineSetSection.h>

#include <algorithm>
#include <array>
#include <cstdint>

namespace reality::core
{
namespace
{

constexpr std::array kRules{
    AssetSectionRule{static_cast<std::uint32_t>(PipelineSetSection::Programs), sizeof(PipelineSetProgram), 1},
    AssetSectionRule{static_cast<std::uint32_t>(PipelineSetSection::Options), sizeof(MaterialOption), 1},
    AssetSectionRule{static_cast<std::uint32_t>(PipelineSetSection::Strings), 1, 1},
};

} // namespace

AssetReadResult PipelineSetView::Open(std::span<const std::byte> file, PipelineSetView& view) noexcept
{
    AssetContainer container;
    const AssetReadResult result =
        AssetContainer::Open(file, PipelineSetFormat::kMagic, PipelineSetFormat::kVersion, kRules, container);
    if (result != AssetReadResult::Success)
    {
        return result;
    }

    PipelineSetView opened;
    opened.m_programs = container.GetArray<PipelineSetProgram>(PipelineSetSection::Programs);
    opened.m_options = container.GetArray<MaterialOption>(PipelineSetSection::Options);
    opened.m_strings = AssetStrings(container.GetArray<std::byte>(PipelineSetSection::Strings));
    // The limit also bounds the search for repetitions below.
    if (opened.m_programs.empty() || opened.m_programs.size() > PipelineSetFormat::kMaxPrograms)
    {
        return AssetReadResult::Corrupt;
    }

    const auto isName = [&opened](FileString name) { return name.m_size != 0 && opened.m_strings.IsValid(name); };
    std::size_t optionCount = 0;
    for (const PipelineSetProgram& program : opened.m_programs)
    {
        if (!isName(program.m_shader) || program.m_firstOption != optionCount ||
            program.m_optionCount > opened.m_options.size() - optionCount)
        {
            return AssetReadResult::Corrupt;
        }
        std::string_view previous;
        for (const MaterialOption& option : opened.GetOptions(program))
        {
            if (!isName(option.m_name) || opened.GetString(option.m_name) <= previous)
            {
                return AssetReadResult::Corrupt;
            }
            previous = opened.GetString(option.m_name);
        }
        optionCount += program.m_optionCount;
    }
    if (optionCount != opened.m_options.size())
    {
        return AssetReadResult::Corrupt;
    }

    const auto isSame = [&opened](const PipelineSetProgram& a, const PipelineSetProgram& b) {
        return a.m_optionCount == b.m_optionCount && opened.GetString(a.m_shader) == opened.GetString(b.m_shader) &&
               std::ranges::equal(opened.GetOptions(a), opened.GetOptions(b),
                                  [&opened](const MaterialOption& x, const MaterialOption& y) {
                                      return x.m_value == y.m_value &&
                                             opened.GetString(x.m_name) == opened.GetString(y.m_name);
                                  });
    };
    for (std::size_t i = 1; i < opened.m_programs.size(); ++i)
    {
        for (std::size_t j = 0; j < i; ++j)
        {
            if (isSame(opened.m_programs[i], opened.m_programs[j]))
            {
                return AssetReadResult::Corrupt;
            }
        }
    }

    view = opened;
    return AssetReadResult::Success;
}

} // namespace reality::core
