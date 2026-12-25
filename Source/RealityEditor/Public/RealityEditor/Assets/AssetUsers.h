#pragma once

#include <RealityCore/Formats/AssetId.h>

#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <unordered_map>
#include <vector>

namespace reality::editor
{

// Who uses each asset: the dependencies of Assets.rmanifest the other way round. For the question before deleting, and for
// "Show Users" in the browser.
//
// It only knows what is cooked: what the open documents have not saved is for them to say. Scenes and prefabs count only if
// the cooker gives their dependencies, which Ticket E.26f checks and completes.
//
// Ownership: the application, one for each cook. Threads: the Game Thread; Read blocks on the disk.
class AssetUsers
{
public:
    // cookedDirectory: with the manifest. false, with the reason in error, and it stays empty, if it cannot be read.
    bool Read(const std::filesystem::path& cookedDirectory, std::string& error);

    // Direct ones, without those that are in assets, sorted by id and without repetition.
    std::vector<core::AssetId> Find(std::span<const core::AssetId> assets) const;

private:
    std::unordered_map<std::uint64_t, std::vector<core::AssetId>> m_users; // By the value of the id that they use.
};

} // namespace reality::editor
