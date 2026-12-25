#pragma once

#include <Cache/CookInput.h>

#include <assimp/IOSystem.hpp>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace reality::cooker
{

// Gives Assimp only files of the source directory. A model names other files (mtllib, buffers) and is
// untrusted, so their paths are relative to that directory and cannot leave it. Names are UTF-8.
class SandboxIOSystem final : public Assimp::IOSystem
{
public:
    // root: canonical. mainPath, relative to it, is served from mainData, already read and validated.
    SandboxIOSystem(std::filesystem::path root, std::string mainPath, std::vector<std::byte> mainData,
                    std::uint64_t maxFileBytes);

    bool Exists(const char* file) const override;
    char getOsSeparator() const override { return '/'; }
    Assimp::IOStream* Open(const char* file, const char* mode = "rb") override;
    void Close(Assimp::IOStream* stream) override;

    // Paths refused for leaving the directory, being too large or not being readable.
    const std::vector<std::string>& GetRefused() const noexcept { return m_refused; }
    // The files that were opened besides the main one, with their paths relative to its directory.
    const std::vector<CookInput>& GetRead() const noexcept { return m_read; }
    // Paths inside the directory that do not exist.
    const std::vector<std::string>& GetMissing() const noexcept { return m_missing; }

private:
    // The file on disk, or an empty path if the name leaves the directory.
    std::filesystem::path Resolve(const std::string& name) const;

    std::filesystem::path m_root;
    std::string m_mainPath;
    std::vector<std::byte> m_mainData;
    std::uint64_t m_maxFileBytes;
    std::vector<std::string> m_refused;
    std::vector<std::string> m_missing;
    std::vector<CookInput> m_read;
};

} // namespace reality::cooker
