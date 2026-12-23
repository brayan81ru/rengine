#include <Material/CorePbrSlot.h>

#include <RealityCore/Formats/CorePbrMaterial.h>

namespace reality::cooker
{

std::string_view CorePbrSlot::GetTextureName(MaterialTextureSlot slot) noexcept
{
    using core::CorePbrMaterial;
    switch (slot)
    {
    case MaterialTextureSlot::BaseColor:
        return CorePbrMaterial::kBaseColorTexture;
    case MaterialTextureSlot::Emissive:
        return CorePbrMaterial::kEmissiveTexture;
    case MaterialTextureSlot::MetallicRoughness:
        return CorePbrMaterial::kMetallicRoughnessTexture;
    case MaterialTextureSlot::Occlusion:
        return CorePbrMaterial::kOcclusionTexture;
    case MaterialTextureSlot::Normal:
    case MaterialTextureSlot::Bump:
        break;
    }
    return CorePbrMaterial::kNormalTexture;
}

} // namespace reality::cooker
