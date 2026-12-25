#pragma once

#include <Project/ExportRecord.h>

#include <RealityCore/Project/ProjectLayout.h>

#include <filesystem>
#include <memory>
#include <string>

namespace reality::cooker
{

// The output folder of an export, replaced as a whole and only at the end. The only class of the export that deletes.
//
//   Builds/Demo/                   the output: RealityExport.txt and the folder of the game
//   Builds/Demo.reality-new/       where the export writes
//   Builds/Demo.reality-old/       the previous one, only while Commit replaces it
//
// It never deletes nor moves what is not of an export:
// - An output that exists must be an empty folder, or have an ExportRecord and no file that is not in it. A file that someone
//   added stops the export, which names it; .DS_Store, Thumbs.db and desktop.ini do not count.
// - Of a previous export, it deletes the files of its record and then the folders that are left empty.
// - A -new or -old folder of an interrupted export is only deleted if it has a record. In a -new one, whose list is not
//   complete, everything is of the export.
// - The output cannot be a link, the root of a volume, the project or a folder that contains it, nor be inside of the project
//   but below Builds/. Compared by their canonical paths. No link is followed when deleting.
//
// Ownership: the export. Threads: one. Two exports to the same output are kept apart by the lock of ProjectExporter, or fail
// because the -new folder is in use.
class ExportOutput
{
public:
    // Checks the output, finishes or undoes what an interrupted Commit left (an -old without output goes back to its place) and
    // creates the -new folder with an incomplete record. nullptr, with the reason in error.
    static std::unique_ptr<ExportOutput> Open(const std::filesystem::path& output, const core::ProjectLayout& project,
                                              std::string& error);

    ~ExportOutput(); // Without a Commit that succeeded, deletes the -new folder. The output stays as it was.

    ExportOutput(const ExportOutput&) = delete;
    ExportOutput& operator=(const ExportOutput&) = delete;

    const std::filesystem::path& GetOutputDirectory() const noexcept { return m_output; } // Canonical.
    const std::filesystem::path& GetWorkDirectory() const noexcept { return m_work; }

    // Writes the record as complete, checks the output again, and renames: output to -old, -new to output. If the second one
    // fails, it undoes the first. Then deletes -old; what cannot be deleted is left for the next export and is not an error.
    // Empty, or why the output could not be replaced, such as a game that is running from it.
    [[nodiscard]] std::string Commit(ExportRecord record);

private:
    ExportOutput(std::filesystem::path output, std::filesystem::path work);

    std::filesystem::path m_output;
    std::filesystem::path m_work;
    bool m_isCommitted = false;
};

} // namespace reality::cooker
