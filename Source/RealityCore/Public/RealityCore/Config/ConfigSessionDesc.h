#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace reality::core
{

// Sources of a ConfigSession. The application fills it from PlatformPaths and PlatformCommandLine;
// tests use a temporary directory and literal arguments. Only read during the constructor.
//
// An empty path means that the source is not used: it is neither read nor written, without a message.
struct ConfigSessionDesc
{
    std::filesystem::path m_projectFile; // ProjectSettings/Engine.ini. Never written.
    std::filesystem::path m_scalabilityFile; // Config/Scalability.ini. Never written.
    std::filesystem::path m_userFile; // In the user's data folder. Created by the first save.

    // Valid UTF-8, without the program name.
    std::vector<std::string> m_arguments;
};

} // namespace reality::core
