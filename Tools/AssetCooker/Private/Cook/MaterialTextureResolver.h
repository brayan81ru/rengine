#pragma once

#include <Cook/CookReport.h>
#include <Import/EmbeddedImage.h>
#include <Import/SourceFormat.h>
#include <Material/BoundTexture.h>
#include <Material/ImportedMaterial.h>
#include <Texture/TextureLibrary.h>

#include <cstddef>
#include <map>
#include <string>
#include <vector>

namespace reality::cooker
{

// Finds the textures of the materials of one model and asks the library for them.
class MaterialTextureResolver
{
public:
    // identity: of the model, which names the textures inside it. embedded: moved into the library as the materials use
    // them.
    MaterialTextureResolver(TextureLibrary& library, std::string modelPath, std::string identity, SourceFormat format,
                            std::vector<EmbeddedImage>& embedded);

    std::vector<BoundTexture> Resolve(const ImportedMaterial& material, CookReport& report);

private:
    std::optional<std::size_t> FindSource(const std::string& reference, CookReport& report);

    TextureLibrary& m_library;
    std::string m_modelPath;
    std::string m_identity;
    SourceFormat m_format;
    std::vector<EmbeddedImage>& m_embedded;
    std::map<std::string, std::size_t> m_added; // Embedded images already in the library.
    std::vector<std::string> m_names; // Used by embedded textures of this model, in lower case.
};

} // namespace reality::cooker
