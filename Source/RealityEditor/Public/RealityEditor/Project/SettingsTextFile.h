#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace reality::editor
{

// A text file of the settings of a project, which somebody else may change while it is edited: another editor, Git. It
// remembers what it read, and never writes over something that it has not seen.
//
// A file that does not exist is not an error: its text is empty, and Write creates it. Files larger than 1 MiB are refused.
//
// Ownership: the document that edits the file. Threads: the Game Thread. Every function but the getters blocks on the disk.
class SettingsTextFile
{
public:
    explicit SettingsTextFile(std::filesystem::path path);

    // Forgets the previous text. false, with the reason in error, if it exists and cannot be read; until the next successful
    // Read, Write fails too.
    [[nodiscard]] bool Read(std::string& error);

    // Of the last Read or Write.
    const std::string& GetText() const noexcept { return m_text; }
    const std::filesystem::path& GetPath() const noexcept { return m_path; }

    // The disk no longer has GetText: it was changed, created, deleted or cannot be read.
    bool HasChangedOnDisk() const;

    // Atomic, and nothing is written if text is already GetText. false, with the reason in error and the file as it was, if
    // HasChangedOnDisk or if it cannot be written.
    [[nodiscard]] bool Write(std::string_view text, std::string& error);

private:
    std::filesystem::path m_path;
    std::string m_text;
    bool m_exists = false;
    bool m_isRead = false;
};

} // namespace reality::editor
