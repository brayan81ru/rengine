#pragma once

#include <Cook/CookReport.h>
#include <Import/EmbeddedImage.h>
#include <Import/ImportedAssetMeta.h>
#include <Import/PendingFile.h>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace reality::cooker
{

// Gives each embedded image of a model a file in its original format in the folder of textures of the model, with its
// .rmeta. It never replaces a file: one that has the same bytes is used as it is, and another name is taken otherwise.
class TextureExtractor
{
public:
    // folder: relative to root, such as "Props/Crate/Textures". identity: of the model. images: every image of the
    // source directory. metadata and catalog must outlive the extractor.
    TextureExtractor(std::filesystem::path root, std::string folder, std::string identity,
                     const std::vector<std::string>& images, std::uint64_t maxFileBytes, const SourceCatalog& catalog,
                     ImportedAssetMeta& metadata);

    // Asset path of the texture of the image: the one that it had inside the model, such as "Props/Crate/Wood.dds".
    // index: of the image in the model, which names what has no name. Empty, with an error, if the image is of no known
    // format.
    std::optional<std::string> Extract(const EmbeddedImage& image, std::size_t index, CookReport& report);

    // The files that do not exist yet.
    std::vector<PendingFile>& GetFiles() noexcept { return m_files; }

private:
    std::filesystem::path m_root;
    std::string m_folder;
    std::string m_identity;
    const SourceCatalog& m_catalog;
    ImportedAssetMeta& m_metadata;
    std::vector<std::string> m_identityNames; // Those that the cooker gives inside the model, in lower case.
    std::uint64_t m_maxFileBytes;
    std::multimap<std::string, std::string> m_existing; // Stem in lower case to path, of the folder.
    std::map<std::string, std::string> m_extracted; // Reference of the image to asset path.
    std::vector<std::string> m_used; // Names taken, in lower case.
    std::vector<PendingFile> m_files;
};

} // namespace reality::cooker
