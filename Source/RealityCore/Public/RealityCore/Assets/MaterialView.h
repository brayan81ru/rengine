#pragma once

#include <RealityCore/Assets/AssetStrings.h>
#include <RealityCore/Formats/AssetId.h>
#include <RealityCore/Formats/AssetReadResult.h>
#include <RealityCore/Formats/AssetType.h>
#include <RealityCore/Formats/FileString.h>
#include <RealityCore/Formats/MaterialInfo.h>
#include <RealityCore/Formats/MaterialOption.h>
#include <RealityCore/Formats/MaterialParameter.h>
#include <RealityCore/Formats/MaterialProgramEntry.h>
#include <RealityCore/Formats/MaterialProgramInfo.h>
#include <RealityCore/Formats/MaterialProgramTexture.h>
#include <RealityCore/Formats/MaterialTexture.h>

#include <cstddef>
#include <span>
#include <string_view>

namespace reality::core
{

// Reads a .rmat in place. An AssetView.
//
// Whether the shader exists and has those parameters, textures and options is for the renderer to check, and so is
// that the parent of an instance is a master: this only sees one file.
//
// Ownership: none; the file must outlive it and everything it returns. It never allocates.
// Threads: immutable once open.
class MaterialView
{
public:
    static constexpr AssetType kAssetType = AssetType::Material;

    MaterialView() noexcept = default; // Without shader, parameters, textures, options nor parent.

    // All the checks of docs/formats/README.md and rmat.md.
    //
    // file: aligned to AssetFileHeader::kSectionAlignment (asserted), as AssetBuffer is.
    [[nodiscard]] static AssetReadResult Open(std::span<const std::byte> file, MaterialView& view) noexcept;

    const MaterialInfo& GetInfo() const noexcept { return m_info; }
    std::string_view GetShader() const noexcept { return m_strings.Get(m_info.m_shader); }

    // The master of an instance, or zero for a master. In an instance, the shader, the blend mode and the flags of
    // GetInfo are a copy of those of the master, the alpha cutoff is its own, and the parameters and textures are only
    // those that replace the ones of the master.
    AssetId GetParent() const noexcept { return m_parent; }
    bool IsInstance() const noexcept { return m_parent != AssetId{}; }

    // Sorted by name. An instance has no options.
    std::span<const MaterialParameter> GetParameters() const noexcept { return m_parameters; }
    std::span<const MaterialTexture> GetTextures() const noexcept { return m_textures; }
    std::span<const MaterialOption> GetOptions() const noexcept { return m_options; }

    // The shader of the master of a material graph. Without HasProgram the rest is empty. The SPIR-V is not checked
    // (rendercore::ShaderLibrary does it); its hash is.
    bool HasProgram() const noexcept { return m_program.m_codeHash != 0; }
    const MaterialProgramInfo& GetProgram() const noexcept { return m_program; }
    std::span<const MaterialProgramTexture> GetProgramTextures() const noexcept { return m_programTextures; }
    std::span<const MaterialProgramEntry> GetProgramEntries() const noexcept { return m_programEntries; }
    std::span<const std::byte> GetProgramCode() const noexcept { return m_programCode; } // Of all the entries.

    // By binary search. nullptr if the material does not give it: use the default of the shader.
    const MaterialParameter* FindParameter(std::string_view name) const noexcept;
    const MaterialTexture* FindTexture(std::string_view name) const noexcept;
    const MaterialOption* FindOption(std::string_view name) const noexcept;

    // A string of this file, such as MaterialParameter::m_name.
    std::string_view GetString(FileString string) const noexcept { return m_strings.Get(string); }

private:
    MaterialInfo m_info;
    std::span<const MaterialParameter> m_parameters;
    std::span<const MaterialTexture> m_textures;
    std::span<const MaterialOption> m_options;
    AssetId m_parent;
    AssetStrings m_strings;
    MaterialProgramInfo m_program;
    std::span<const MaterialProgramTexture> m_programTextures;
    std::span<const MaterialProgramEntry> m_programEntries;
    std::span<const std::byte> m_programCode;
};

} // namespace reality::core
