#pragma once

#include <RealityCore/Project/ProjectDescriptor.h>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace reality::core
{

// The text of Project.rproject, which marks the root of a project. An IniDocument, so that the runtime reads it without a
// JSON library:
//
//   [Project]
//   FormatVersion = 1
//   Name = Sandbox
//   EngineVersion = 0.1.0
//
// The version is that of the file and of the folders of ProjectLayout. A newer one is an error, and the file is not touched.
//
// Stateless. Threads: any.
class ProjectFile
{
public:
    ProjectFile() = delete;

    static constexpr std::string_view kFileName = "Project.rproject";
    static constexpr std::uint32_t kVersion = 1;

    // Empty, with the reason in error, if it is not UTF-8, has no valid FormatVersion or Name, or is of a newer version.
    // Unknown keys are ignored.
    static std::optional<ProjectDescriptor> Read(std::string_view text, std::string& error);

    // previous: the current text of the file, whose comments and unknown keys are kept. Empty for a new one.
    static std::string Write(const ProjectDescriptor& descriptor, std::string_view previous = {});

    // 1 to 64 bytes of UTF-8 that can name a folder in every platform: without control characters nor \ / : * ? " < > |,
    // without a space or a point at the ends, and not a reserved name of Windows, such as "CON".
    static bool IsValidName(std::string_view name) noexcept;
};

} // namespace reality::core
