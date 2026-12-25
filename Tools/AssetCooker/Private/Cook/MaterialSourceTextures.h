#pragma once

#include <Cook/CookReport.h>
#include <Cook/PendingMaterial.h>
#include <Texture/TextureLibrary.h>

#include <RealityAssetMeta/Material/MaterialDescription.h>
#include <RealityAssetMeta/Material/MaterialSource.h>
#include <RealityCore/Material/MaterialTextureUsage.h>

#include <cstddef>
#include <optional>
#include <string_view>
#include <vector>

namespace reality::cooker
{

// The textures of the materials that come from a text. The path of a texture is only known once every material has asked
// for its own, so the descriptions name each one by a token until then: its position here plus one.
//
// Lifetime: of a run; the library must outlive it. Threads: one.
class MaterialSourceTextures
{
public:
    explicit MaterialSourceTextures(TextureLibrary& library);

    // For MaterialResolver::FindTexture: the token of the texture of a path, for the use that a shader gives it.
    std::optional<core::AssetId> Find(std::string_view path, core::MaterialTextureUsage usage, CookReport& report);

    core::AssetId Add(std::size_t source, TextureVariant variant);

    // Asks the library for the textures that source gives, once description is resolved with tokens of Find.
    void Require(const assetmeta::MaterialSource& source, const assetmeta::MaterialDescription& description);

    // The textures of the description, out of its tokens.
    std::vector<BoundTexture> Bind(const assetmeta::MaterialDescription& description) const;

private:
    struct Token
    {
        std::size_t source = 0; // Of TextureLibrary.
        TextureVariant variant = TextureVariant::Color;
    };

    TextureLibrary& m_library;
    std::vector<Token> m_tokens{};
};

} // namespace reality::cooker
