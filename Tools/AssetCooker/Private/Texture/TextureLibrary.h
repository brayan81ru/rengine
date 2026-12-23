#pragma once

#include <Cook/CookReport.h>
#include <Cook/CookSettings.h>
#include <Output/CookedAsset.h>
#include <Texture/DecodedImage.h>
#include <Texture/TextureVariant.h>

#include <RealityCore/Threading/ThreadPool.h>

#include <cstddef>
#include <filesystem>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace reality::cooker
{

// The images of a run and the textures that are cooked from them: one per use (TextureVariant).
//
// "Dir/Wood.png" gives "Dir/Wood.dds". If it has several uses, the first keeps that name and the
// others are "Dir/Wood_linear.dds" and "Dir/Wood_normal.dds".
class TextureLibrary
{
public:
    // imagePaths: relative to root, UTF-8 with '/', sorted. Each one is a source.
    TextureLibrary(std::filesystem::path root, const std::vector<std::string>& imagePaths,
                   const CookSettings& settings);

    // The source of a texture that a model names by path, or empty: with a warning if it cannot be
    // used, with an error if the reference is not acceptable.
    std::optional<std::size_t> Find(const std::string& modelPath, const std::string& reference, bool isUri,
                                    CookReport& report) const;

    // The source of the texture of an asset path, such as "Dir/Wood.dds" for "Dir/Wood.png": the name that does not
    // depend on the uses, since the cooker chooses the file of each one. Empty, with an error, if there is none.
    std::optional<std::size_t> FindByAssetPath(std::string_view assetPath, CookReport& report) const;

    // The path of a source without extension, which names its textures.
    const std::string& GetStem(std::size_t source) const { return m_sources[source].stem; }

    // A new source from the bytes of an image inside a model. outputStem: its path without ".dds".
    std::size_t AddEmbedded(std::string outputStem, std::vector<std::byte> data);

    // Whether the image has one color channel. Empty, with an error, if it cannot be read.
    std::optional<bool> IsGray(std::size_t source, CookReport& report) const;

    // singleChannel: this use only reads the red channel.
    void Require(std::size_t source, TextureVariant variant, bool singleChannel);

    // Logical path of a required texture. Only once every Require has been made.
    std::string GetPath(std::size_t source, TextureVariant variant) const;

    // Cooks what was required, and every image file that nothing requires: a gray one as linear data,
    // the others as color.
    std::vector<CookedAsset> Cook(core::ThreadPool& pool, CookReport& report) const;

private:
    struct Source
    {
        std::string context; // Name in the messages.
        std::string stem;
        std::filesystem::path file; // Empty for an embedded image.
        std::vector<std::byte> data; // Of an embedded image.
        std::set<TextureVariant> variants;
        bool needsAllChannels = false; // Some use of the data reads more than red.
    };

    std::optional<DecodedImage> Decode(const Source& source, CookReport& report) const;

    std::filesystem::path m_root;
    const CookSettings& m_settings;
    std::vector<Source> m_sources;
    std::map<std::string, std::size_t> m_files; // Relative path to source.
    std::map<std::string, std::string> m_lowerCase; // Lower case to real spelling.
};

} // namespace reality::cooker
