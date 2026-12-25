#pragma once

#include <filesystem>
#include <memory>
#include <optional>

namespace reality::core
{

// Holds a file that only one process can hold at a time, for development tools: a project open in two editors would lose
// changes. One implementation per OS in Private/Platform/<OS>.
//
// The system releases it when the process ends, also if it crashes, so a file left behind locks nothing. The file is empty
// and is not deleted.
//
// Ownership: whoever acquires it; movable. Threads: one at a time.
class PlatformFileLock
{
public:
    // Does not wait. Creates the file; its folder must exist. Empty if another process holds it, or this one through another
    // object, or it cannot be created.
    static std::optional<PlatformFileLock> TryAcquire(const std::filesystem::path& file);

    ~PlatformFileLock();
    PlatformFileLock(PlatformFileLock&& other) noexcept;
    PlatformFileLock& operator=(PlatformFileLock&& other) noexcept;
    PlatformFileLock(const PlatformFileLock&) = delete;
    PlatformFileLock& operator=(const PlatformFileLock&) = delete;

private:
    struct Impl;
    explicit PlatformFileLock(std::unique_ptr<Impl> impl) noexcept;

    std::unique_ptr<Impl> m_impl;
};

} // namespace reality::core
