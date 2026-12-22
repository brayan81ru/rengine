#pragma once

#include <RealityCore/Assets/AssetStrings.h>
#include <RealityCore/Formats/AssetReadResult.h>
#include <RealityCore/Formats/AssetType.h>
#include <RealityCore/Formats/FileString.h>
#include <RealityCore/Formats/MaterialInfo.h>
#include <RealityCore/Formats/MaterialParameter.h>
#include <RealityCore/Formats/MaterialTexture.h>

#include <cstddef>
#include <span>
#include <string_view>

namespace reality::core
{

// Reads a .rmat in place. An AssetView.
//
// Whether the shader exists and has those parameters and textures is for the renderer to check.
//
// Ownership: none; the file must outlive it and everything it returns. It never allocates.
// Threads: immutable once open.
class MaterialView
{
public:
    static constexpr AssetType kAssetType = AssetType::Material;

    MaterialView() noexcept = default; // Without shader, parameters nor textures.

    // All the checks of docs/formats/README.md and rmat.md.
    //
    // file: aligned to AssetFileHeader::kSectionAlignment (asserted), as AssetBuffer is.
    [[nodiscard]] static AssetReadResult Open(std::span<const std::byte> file, MaterialView& view) noexcept;

    const MaterialInfo& GetInfo() const noexcept { return m_info; }
    std::string_view GetShader() const noexcept { return m_strings.Get(m_info.m_shader); }

    // Sorted by name.
    std::span<const MaterialParameter> GetParameters() const noexcept { return m_parameters; }
    std::span<const MaterialTexture> GetTextures() const noexcept { return m_textures; }

    // By binary search. nullptr if the material does not give it: use the default of the shader.
    const MaterialParameter* FindParameter(std::string_view name) const noexcept;
    const MaterialTexture* FindTexture(std::string_view name) const noexcept;

    // A string of this file, such as MaterialParameter::m_name.
    std::string_view GetString(FileString string) const noexcept { return m_strings.Get(string); }

private:
    MaterialInfo m_info;
    std::span<const MaterialParameter> m_parameters;
    std::span<const MaterialTexture> m_textures;
    AssetStrings m_strings;
};

} // namespace reality::core
