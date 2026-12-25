#pragma once

#include <filesystem>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace reality::editor
{

// Changes of files that are done all or none: unless Commit is called, the destructor undoes them in reverse order. It
// never replaces a file. After the first step that fails, the others do nothing and return false.
//
// Ownership: the caller. Threads: any, one at a time; it blocks on the disk.
class AssetFileTransaction
{
public:
    AssetFileTransaction() = default;
    ~AssetFileTransaction();

    AssetFileTransaction(const AssetFileTransaction&) = delete;
    AssetFileTransaction& operator=(const AssetFileTransaction&) = delete;

    // A file or a folder. Only the case of the name may change over itself.
    bool Move(const std::filesystem::path& from, const std::filesystem::path& to);
    bool Copy(const std::filesystem::path& from, const std::filesystem::path& to); // A file.
    bool Write(const std::filesystem::path& file, std::string_view text); // A new file.
    bool CreateDirectories(const std::filesystem::path& directory);

    // The reason of the first failure, for the user. Empty: none.
    const std::string& GetError() const noexcept { return m_error; }

    void Commit() noexcept { m_undo.clear(); }

private:
    bool CheckFree(const std::filesystem::path& to);
    bool Fail(std::string_view action, const std::filesystem::path& path);

    std::vector<std::function<void()>> m_undo{};
    std::string m_error{};
};

} // namespace reality::editor
