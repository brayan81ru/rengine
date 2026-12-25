#pragma once

#include <RealityAssetMeta/Material/MaterialSourceOption.h>
#include <RealityCore/Formats/AssetId.h>
#include <RealityCore/Formats/MaterialAddressMode.h>
#include <RealityCore/Formats/MaterialBlendMode.h>
#include <RealityCore/Formats/MaterialFilter.h>
#include <RealityCore/Formats/MaterialParameterType.h>

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace reality::assetmeta
{

// Everything that a .rmat says, whatever it was made from: a source, a model or another .rmat. What MaterialWriter turns
// into bytes. As in the format, only the values that the material gives: the others are those of the shader, or of m_parent.
struct MaterialDescription
{
    struct Parameter
    {
        std::string m_name{};
        core::MaterialParameterType m_type = core::MaterialParameterType::Float;
        std::array<float, 4> m_value{}; // Finite, without -0. Components beyond the type are zero.

        friend bool operator==(const Parameter&, const Parameter&) = default;
    };

    struct Texture
    {
        std::string m_name{}; // In the shader.
        core::AssetId m_texture{}; // Of the .dds cooked for the use that the shader declares.
        core::MaterialAddressMode m_addressU = core::MaterialAddressMode::Repeat;
        core::MaterialAddressMode m_addressV = core::MaterialAddressMode::Repeat;
        core::MaterialFilter m_filter = core::MaterialFilter::Linear;
        std::uint8_t m_texCoordSet = 0;

        friend bool operator==(const Texture&, const Texture&) = default;
    };

    std::string m_shader{}; // core::MaterialShaderDesc::m_name.
    core::MaterialBlendMode m_blendMode = core::MaterialBlendMode::Opaque;
    bool m_twoSided = false;
    float m_alphaCutoff = 0.5f;
    core::AssetId m_parent{}; // The master of an instance, never another instance. Zero: this is a master.
    std::vector<Parameter> m_parameters{}; // Different names, in any order: MaterialWriter sorts.
    std::vector<Texture> m_textures{}; // Same.
    std::vector<MaterialSourceOption> m_options{}; // Same. Empty in an instance.

    friend bool operator==(const MaterialDescription&, const MaterialDescription&) = default;
};

} // namespace reality::assetmeta
