#pragma once

#include <filesystem>
#include <optional>
#include <string_view>
#include <vector>

namespace reality::core
{

// The file dialogs of the system, for development tools. One implementation per OS in Private/Platform/<OS>.
//
// They are modal: they return when the user closes them. Nothing if the platform has none, so that the caller asks for
// the path itself; an empty list if the user cancels.
//
// Threads: the main thread.
class PlatformFileDialog
{
public:
    PlatformFileDialog() = delete;

    // Several files may be chosen. title is UTF-8. patterns: of the files shown, such as "*.glb;*.png"; ASCII.
    static std::optional<std::vector<std::filesystem::path>> OpenFiles(std::string_view title, std::string_view patterns);

    static std::optional<std::vector<std::filesystem::path>> OpenFolders(std::string_view title);
};

} // namespace reality::core
