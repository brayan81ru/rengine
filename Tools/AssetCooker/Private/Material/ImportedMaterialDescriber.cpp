#include <Material/ImportedMaterialDescriber.h>

#include <RealityCore/Formats/CorePbrMaterial.h>

#include <string>

namespace reality::cooker
{

assetmeta::MaterialDescription ImportedMaterialDescriber::Describe(const ImportedMaterial& material)
{
    using core::CorePbrMaterial;
    using Type = core::MaterialParameterType;

    assetmeta::MaterialDescription description;
    description.m_shader = CorePbrMaterial::kShader;
    description.m_blendMode = material.blendMode;
    description.m_twoSided = material.twoSided;
    description.m_alphaCutoff = material.alphaCutoff;
    description.m_parameters = {
        {std::string(CorePbrMaterial::kBaseColorFactor), Type::Float4,
         {material.baseColor[0], material.baseColor[1], material.baseColor[2], material.baseColor[3]}},
        {std::string(CorePbrMaterial::kMetallicFactor), Type::Float, {material.metallic}},
        {std::string(CorePbrMaterial::kRoughnessFactor), Type::Float, {material.roughness}},
        {std::string(CorePbrMaterial::kNormalScale), Type::Float, {material.normalScale}},
        {std::string(CorePbrMaterial::kOcclusionStrength), Type::Float, {material.occlusionStrength}},
        {std::string(CorePbrMaterial::kEmissiveFactor), Type::Float3,
         {material.emissive[0], material.emissive[1], material.emissive[2]}},
    };
    return description;
}

} // namespace reality::cooker
