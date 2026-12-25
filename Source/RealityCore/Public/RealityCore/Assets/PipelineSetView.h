#pragma once

#include <RealityCore/Assets/AssetStrings.h>
#include <RealityCore/Formats/AssetReadResult.h>
#include <RealityCore/Formats/FileString.h>
#include <RealityCore/Formats/MaterialOption.h>
#include <RealityCore/Formats/PipelineSetProgram.h>

#include <cstddef>
#include <span>
#include <string_view>

namespace reality::core
{

// Reads a pipeline set in place. See PipelineSetFormat. As ManifestView, it is not an AssetView.
//
// Ownership: none; the file must outlive it and everything it returns. It never allocates.
// Threads: immutable once open.
class PipelineSetView
{
public:
    PipelineSetView() noexcept = default; // Without programs.

    // All the checks of docs/formats/README.md and PipelineSetProgram. Whether the shaders and the options exist is for
    // whoever has the MaterialShaderRegistry.
    //
    // file: aligned to AssetFileHeader::kSectionAlignment (asserted), as AssetBuffer is.
    [[nodiscard]] static AssetReadResult Open(std::span<const std::byte> file, PipelineSetView& view) noexcept;

    std::span<const PipelineSetProgram> GetPrograms() const noexcept { return m_programs; }

    // program: of this set.
    std::span<const MaterialOption> GetOptions(const PipelineSetProgram& program) const noexcept
    {
        return m_options.subspan(program.m_firstOption, program.m_optionCount);
    }
    std::string_view GetString(FileString string) const noexcept { return m_strings.Get(string); }

private:
    std::span<const PipelineSetProgram> m_programs;
    std::span<const MaterialOption> m_options; // Of all the programs.
    AssetStrings m_strings;
};

} // namespace reality::core
