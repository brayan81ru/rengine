#pragma once

#include <Cache/CookCache.h>
#include <Cook/CookReport.h>
#include <Cook/CookSettings.h>
#include <Cook/SourceCatalog.h>
#include <Output/CookedAsset.h>
#include <Texture/DecodedImage.h>
#include <Texture/TextureVariant.h>

#include <RealityCore/Threading/ThreadPool.h>

#include <cstddef>
#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace reality::cooker
{

// The images of a run and the textures that are cooked from them: one per use (TextureVariant).
//
// "Dir/Wood.png" gives "Dir/Wood.dds". If it has several uses, the first keeps that name and the
// others are "Dir/Wood_linear.dds" and "Dir/Wood_normal.dds". With a catalog, the textures are named after the identity
// of their image and cooked with its settings.
class TextureLibrary
{
public:
    // imagePaths: relative to root, UTF-8 with '/', sorted. Each one is a source. catalog: nullptr for the path as
    // identity and the settings of the run; otherwise it must outlive the library.
    TextureLibrary(std::filesystem::path root, const std::vector<std::string>& imagePaths,
                   const CookSettings& settings, const SourceCatalog* catalog = nullptr);

    // The source of a texture that a model names by path, relative to the identity of the model or to where it is now,
    // or empty: with a warning if it cannot be used, with an error if the reference is not acceptable.
    std::optional<std::size_t> Find(const std::string& modelPath, const std::string& modelIdentity,
                                    const std::string& reference, bool isUri, CookReport& report) const;

    // The source of the texture of an asset path, such as "Dir/Wood.dds" for "Dir/Wood.png": the name that does not
    // depend on the uses, since the cooker chooses the file of each one. The identity path or, if there is none, that of
    // the current place of the source. Empty, with an error, if there is none.
    std::optional<std::size_t> FindByAssetPath(std::string_view assetPath, CookReport& report) const;

    // The identity path of a source without extension, which names its textures.
    const std::string& GetStem(std::size_t source) const { return m_sources[source].stem; }

    // A new source from the bytes of an image inside a model. outputStem: its path without ".dds".
    std::size_t AddEmbedded(std::string outputStem, std::vector<std::byte> data, std::string modelPath);

    // Whether the image has one color channel. Empty, with an error, if it cannot be read.
    std::optional<bool> IsGray(std::size_t source, CookReport& report) const;

    // singleChannel: this use only reads the red channel.
    void Require(std::size_t source, TextureVariant variant, bool singleChannel);

    // Logical path of a required texture. Only once every Require has been made.
    std::string GetPath(std::size_t source, TextureVariant variant) const;

    // Cooks what was required, and every image file that nothing requires: a gray one as linear data,
    // the others as color. Those that the cache has are not decoded nor compressed.
    // isWanted: if given, asked with the path of each image that nothing requires, which is left out if it says no.
    std::vector<CookedAsset> Cook(core::ThreadPool& pool, const CookCache& cache, CookReport& report,
                                  const std::function<bool(const std::string&)>& isWanted = {}) const;

private:
    struct Source
    {
        std::string context{}; // Name in the messages.
        std::string stem{};
        std::string path{}; // Of the source file that has it: the image, or the model of an embedded one.
        std::filesystem::path file{}; // Empty for an embedded image.
        std::vector<std::byte> data{}; // Of an embedded image.
        TextureSettings settings{};
        std::set<TextureVariant> variants{};
        bool needsAllChannels = false; // Some use of the data reads more than red.
    };

    std::optional<std::vector<std::byte>> Read(const Source& source, CookReport& report) const;
    std::optional<DecodedImage> Decode(const Source& source, std::span<const std::byte> data, std::string& warning,
                                       CookReport& report) const;
    void CookSource(std::size_t index, core::ThreadPool& pool, const CookCache& cache,
                    std::vector<CookedAsset>& assets, CookReport& report) const;

    std::filesystem::path m_root;
    const CookSettings& m_settings;
    const SourceCatalog* m_catalog = nullptr;
    std::vector<Source> m_sources;
    std::map<std::string, std::size_t> m_files; // Relative path to source.
    std::map<std::string, std::size_t> m_identities; // Identity, with the extension of the file, to source.
    std::map<std::string, std::string> m_lowerCase; // Lower case to real spelling.
};

} // namespace reality::cooker
