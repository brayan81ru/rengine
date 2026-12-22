#pragma once

#include <optional>
#include <string>
#include <vector>

namespace reality::core
{

// Arguments the running process was started with. One implementation per OS in
// Private/Platform/<OS>. They come from the OS and not from main, whose argv uses the ANSI code page
// on Windows.
//
// Only the application calls it: everything else receives the arguments as a parameter, so that it
// can be tested without a real command line.
class PlatformCommandLine
{
public:
    // In order, as valid UTF-8 and without the program name. Empty arguments are kept. One that is
    // not valid Unicode becomes an empty string, so that the others keep their position.
    // Empty result if the OS does not provide them. Does not log. Safe from any thread.
    static std::optional<std::vector<std::string>> GetArguments();
};

} // namespace reality::core
