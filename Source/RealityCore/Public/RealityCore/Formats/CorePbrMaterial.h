#pragma once

#include <string_view>

namespace reality::core
{

// Names that Core_PBR uses in a .rmat. The cooker writes them and the renderer reads them.
// Meaning and defaults are those of the material of glTF 2.0; each factor multiplies its texture. Reflectance is
// not of glTF but of Filament, and its default is the 4 % of glTF.
// Source: https://registry.khronos.org/glTF/specs/2.0/glTF-2.0.html#materials
struct CorePbrMaterial
{
    static constexpr std::string_view kShader = "Core_PBR";

    // Parameters.
    static constexpr std::string_view kBaseColorFactor = "BaseColorFactor"; // Float4, 1. Linear RGB and alpha.
    static constexpr std::string_view kMetallicFactor = "MetallicFactor"; // Float, 1.
    static constexpr std::string_view kRoughnessFactor = "RoughnessFactor"; // Float, 1. Perceptual roughness.
    static constexpr std::string_view kReflectance = "Reflectance"; // Float, 0.5. F0 of dielectrics: 0.16 * reflectance^2.
    static constexpr std::string_view kNormalScale = "NormalScale"; // Float, 1. Of X and Y.
    static constexpr std::string_view kOcclusionStrength = "OcclusionStrength"; // Float, 1.
    // Float3, 0. Luminance in cd/m2: emissiveFactor * emissiveStrength (KHR_materials_emissive_strength).
    static constexpr std::string_view kEmissiveFactor = "EmissiveFactor";

    // Textures.
    static constexpr std::string_view kBaseColorTexture = "BaseColorTexture"; // sRGB, straight alpha.
    static constexpr std::string_view kMetallicRoughnessTexture = "MetallicRoughnessTexture"; // Linear: G roughness, B metallic.
    static constexpr std::string_view kNormalTexture = "NormalTexture"; // Linear: RG are X and Y (+Y up), Z is rebuilt.
    static constexpr std::string_view kOcclusionTexture = "OcclusionTexture"; // Linear: R.
    static constexpr std::string_view kEmissiveTexture = "EmissiveTexture"; // sRGB, or linear if it is HDR.
};

} // namespace reality::core
