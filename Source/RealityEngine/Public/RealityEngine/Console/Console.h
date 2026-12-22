#pragma once

#include <RealityEngine/Console/ConsoleCommands.h>
#include <RealityEngine/Console/ConsoleEditor.h>
#include <RealityEngine/Console/ConsoleHistory.h>
#include <RealityEngine/Console/ConsoleOutput.h>
#include <RealityEngine/Console/KeyRepeater.h>

#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace reality::core
{
class InputSystem;
}

namespace reality::engine
{

class ConsoleLogSink;

// The console of a running game: what is written, what it answers and what the log says. ConsoleView draws it.
//
//   input.Update();
//   console.Update(input, seconds);
//   if (!console.IsOpen()) { ... the input of the game: everything else ignores it while it is open ... }
//   CVarRegistry::Get().DispatchChanges(); // After it, so that the callbacks run in the same frame.
//   ...
//   consoleView.Draw(console, *font.Get(), size, ui);
//   extractor.ExtractUi(ui, proxy);
//
// Keys: the one above Tab opens and closes it, wherever the layout puts its character, which is not written. Escape
// closes it. Enter runs the line. Up and Down go through the history. Tab completes the name before the cursor: up to
// what all the candidates share, and then one after another; if there is more than one, they are listed. PageUp and
// PageDown move the output; Left, Right, Home, End, Backspace and Delete edit the line.
//
// CVars:
// - sys.Console.Enabled: whether it can be opened. DevelopmentOnly. Defaults to true, and to false in Shipping, where
//   the project may enable it in its .ini.
// - sys.Console.MaxLines, sys.Console.MaxHistory: read once, by the constructor. Default to 1000 and 100, at least 1.
//   StartupOnly.
//
// Ownership: the application. While it exists, it has a sink in core::Logger.
// Lifetime: the CVarRegistry must outlive it.
// Threads: the Game Thread.
class Console
{
public:
    explicit Console(core::CVarRegistry& cvars);
    ~Console();

    Console(const Console&) = delete;
    Console& operator=(const Console&) = delete;

    // Once per frame, also while it is closed, which only takes the log and looks at the key that opens it.
    // seconds: since the last frame, not negative.
    void Update(const core::InputSystem& input, float seconds);

    // Also true in the frame that closes it, so that its key does nothing else.
    bool IsOpen() const noexcept { return m_isOpen || m_wasOpen; }
    void SetOpen(bool isOpen) noexcept;

    // To add those of the application.
    ConsoleCommands& GetCommands() noexcept { return m_commands; }

    // Runs a line as if it had been written: it is shown and goes to the history.
    void Execute(std::string_view line);

    // For ConsoleView.
    const ConsoleOutput& GetOutput() const noexcept { return m_output; }
    const ConsoleEditor& GetEditor() const noexcept { return m_editor; }
    std::size_t GetScroll() const noexcept { return m_scroll; }

private:
    void Edit(const core::InputSystem& input, float seconds);
    void Complete();

    ConsoleOutput m_output;
    ConsoleCommands m_commands;
    ConsoleHistory m_history;
    ConsoleEditor m_editor;
    std::shared_ptr<ConsoleLogSink> m_sink;

    std::vector<KeyRepeater> m_repeaters; // In the order of the keys in Edit.
    std::vector<std::string> m_candidates; // While Tab goes through them.
    std::size_t m_candidate = 0;
    std::size_t m_scroll = 0; // Lines from the end. 0 follows the new ones.
    bool m_isOpen = false;
    bool m_wasOpen = false; // In the previous frame.
};

} // namespace reality::engine
