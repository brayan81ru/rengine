#pragma once

#include <filesystem>

// Fresh directory with a non ASCII name, spaces and "++", removed on destruction.
class ScopedTempDirectory
{
public:
    ScopedTempDirectory();
    ~ScopedTempDirectory();

    ScopedTempDirectory(const ScopedTempDirectory&) = delete;
    ScopedTempDirectory& operator=(const ScopedTempDirectory&) = delete;

    const std::filesystem::path& GetPath() const { return m_path; }

private:
    std::filesystem::path m_path;
};
