#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>

namespace reality::core
{

// File operations without a portable equivalent, used by FileSystem for atomic writes.
// One implementation per OS in Private/Platform/<OS>.
class PlatformFile
{
public:
    // Creates file, which must not exist, writes data and flushes it to disk. target is the file
    // that it is going to replace, if any: fails if that one is read-only and takes over its
    // permissions where the OS has them. Removes file again on failure.
    static bool WriteNewFile(const std::filesystem::path& file, std::span<const std::byte> data,
                             const std::filesystem::path& target) noexcept;

    // Atomically renames source to target, replacing it. Both must be in the same directory.
    static bool RenameOver(const std::filesystem::path& source, const std::filesystem::path& target) noexcept;

    static std::uint32_t CurrentProcessId() noexcept;
};

} // namespace reality::core
