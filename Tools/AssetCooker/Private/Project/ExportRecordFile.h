#pragma once

#include <Project/ExportRecord.h>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace reality::cooker
{

// The text of an ExportRecord. Next to the folder of the game, never inside: it is not distributed.
//
//   RealityExport 1
//   state complete            or "incomplete"
//   project Sandbox
//   profile Windows High
//   platform windows
//   engine 0.1.0
//   files 2                   then one path for each line
//   Sandbox/Game/Project.rproject
//   Sandbox/Sandbox.exe
//
// UTF-8 with '\n'. Lines of its own and not an .ini: there may be tens of thousands of files.
//
// Stateless. Threads: any.
class ExportRecordFile
{
public:
    ExportRecordFile() = delete;

    static constexpr std::string_view kFileName = "RealityExport.txt";
    static constexpr std::uint32_t kVersion = 1;

    // Empty if it is not exactly that text: another version, a wrong count, or a path that is absolute, has ".." or is
    // repeated. Whoever reads it deletes those files, so nothing is guessed.
    static std::optional<ExportRecord> Read(std::string_view text);

    static std::string Write(const ExportRecord& record);
};

} // namespace reality::cooker
