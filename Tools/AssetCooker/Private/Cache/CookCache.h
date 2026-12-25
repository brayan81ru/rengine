#pragma once

#include <Cache/CookCacheRecord.h>
#include <Output/CookedAsset.h>

#include <filesystem>
#include <optional>

namespace reality::cooker
{

// Results of other runs, in a directory given with --cache. It can be deleted at any moment, and shared by all the profiles.
//
// The hash of the record names the file, which has the whole record: it is compared before using it, so a collision cooks
// again instead of giving another asset. A damaged file is the same as none. Writing is atomic, and a failure only loses
// speed.
//
// Ownership: a run. Threads: Find and Store are safe from any thread.
class CookCache
{
public:
    // An empty directory disables it: Find finds nothing and Store does nothing.
    explicit CookCache(std::filesystem::path directory);

    // The bytes and the dependencies are checked with their hash.
    std::optional<CookedAsset> Find(const CookCacheRecord& record) const;

    void Store(const CookCacheRecord& record, const CookedAsset& asset) const;

private:
    std::filesystem::path m_directory;
};

} // namespace reality::cooker
