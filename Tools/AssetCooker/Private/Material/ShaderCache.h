#pragma once

#include <RealityCore/Material/MaterialEntryCode.h>

#include <cstddef>
#include <filesystem>
#include <optional>
#include <span>
#include <vector>

namespace reality::cooker
{

// The compiled entry points of the graphs, a file for each key, which is all that they were compiled from. The file has
// the whole key, compared before using it, and a hash of itself: a damaged one is the same as none. Writing is atomic,
// and a failure only loses speed.
//
// Ownership: a run. Threads: safe from any thread.
class ShaderCache
{
public:
    // An empty directory disables it.
    explicit ShaderCache(const std::filesystem::path& directory);

    std::optional<std::vector<core::MaterialEntryCode>> Find(std::span<const std::byte> key) const;
    void Store(std::span<const std::byte> key, std::span<const core::MaterialEntryCode> entries) const;

private:
    std::filesystem::path GetFile(std::span<const std::byte> key) const;

    const std::filesystem::path& m_directory;
};

} // namespace reality::cooker
