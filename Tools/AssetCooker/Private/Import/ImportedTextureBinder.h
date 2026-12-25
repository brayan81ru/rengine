#pragma once

#include <Cook/CookReport.h>
#include <Cook/CookSettings.h>
#include <Cook/ScanResult.h>
#include <Cook/SourceCatalog.h>
#include <Cook/SourceFile.h>
#include <Import/ImportedModel.h>
#include <Import/TextureExtractor.h>
#include <Texture/TextureLibrary.h>

#include <RealityAssetMeta/Material/MaterialSourceTexture.h>

#include <cstddef>
#include <filesystem>
#include <span>
#include <string>
#include <vector>

namespace reality::cooker
{

// The textures of the materials that an import creates, as their .rmaterial name them, by identity path: an embedded
// image gets a file in the folder of textures of the model, and an external one is named where it is.
class ImportedTextureBinder
{
public:
    // Every argument but folder (of the textures of the model, relative to root) and identity (of the model) must
    // outlive the binder.
    ImportedTextureBinder(const std::filesystem::path& root, const SourceFile& source, const ScanResult& sources,
                          const ImportedModel& model, const std::string& folder, const std::string& identity,
                          const SourceCatalog& catalog, ImportedAssetMeta& metadata, const CookSettings& settings,
                          CookReport& report);

    // Those that the cooker would leave out are left out, with the same warnings.
    std::vector<assetmeta::MaterialSourceTexture> Bind(const ImportedMaterial& material);

    // The image files that do not exist yet.
    std::vector<PendingFile>& GetFiles() noexcept { return m_extractor.GetFiles(); }

private:
    bool CanBeNormal(std::span<const std::byte> data, const std::string& name, const ImportedTexture& texture);
    void WarnGray(const ImportedTexture& texture);

    const SourceFile& m_source;
    std::string m_identity;
    const ImportedModel& m_model;
    const CookSettings& m_settings;
    CookReport& m_report;
    TextureLibrary m_library; // Of the image files of the source directory.
    TextureExtractor m_extractor;
};

} // namespace reality::cooker
