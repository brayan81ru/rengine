#pragma once

#include <functional>
#include <string>

namespace reality::engine
{

class ConsoleOutput;
struct ConsoleArguments;

// Something that the console can do, besides reading and writing CVars. See ConsoleCommands.
struct ConsoleCommand
{
    // Runs on the Game Thread, inside of ConsoleView::Draw or Console::Execute: before the systems. Must not throw.
    using Function = std::function<void(const ConsoleArguments& arguments, ConsoleOutput& output)>;

    std::string name; // As the ones of the CVars: "scene.save".
    std::string help; // One line: the arguments and what it does.
    Function function;
};

} // namespace reality::engine
