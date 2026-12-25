#include <RealityEditorUI/Commands/CommandRegistry.h>
#include <RealityEditorUI/Commands/ShortcutContext.h>

#include "EditorUiFixture.h"

#include <doctest/doctest.h>

using namespace reality::editorui;

TEST_CASE("Commands: the focused panel wins, and no shortcut acts while typing, in a dialog or while navigating")
{
    CommandRegistry commands;
    constexpr ImGuiKeyChord kChord = ImGuiMod_Ctrl | ImGuiKey_S;
    commands.Add({.id = "global", .shortcut = kChord, .execute = [] {}});
    commands.Add({.id = "panel", .shortcut = kChord, .panel = "console", .execute = [] {}});
    commands.Add({.id = "taken", .shortcut = kChord, .execute = [] {}});

    CHECK(commands.Find("taken")->shortcut == ImGuiKey_None);
    CHECK_FALSE(commands.SetShortcut("taken", kChord));
    CHECK(commands.FindShortcut(kChord, {})->id == "global");
    CHECK(commands.FindShortcut(kChord, {.focusedPanel = "console"})->id == "panel");
    CHECK(commands.FindShortcut(kChord, {.isTyping = true}) == nullptr);
    CHECK(commands.FindShortcut(kChord, {.isDialogOpen = true}) == nullptr);
    CHECK(commands.FindShortcut(kChord, {.isNavigating = true}) == nullptr);
}

TEST_CASE("Commands: a key press executes one command, with exactly its modifiers")
{
    EditorUiFixture f;
    CommandRegistry commands;
    int saved = 0;
    commands.Add({.id = "save", .shortcut = ImGuiMod_Ctrl | ImGuiKey_S, .execute = [&saved] { ++saved; }});
    // On macOS Dear ImGui turns Ctrl into Cmd when a key is added; the test presses Ctrl on every platform.
    ImGui::GetIO().ConfigMacOSXBehaviors = false;
    const auto press = [&](bool isShiftDown) {
        ImGuiIO& io = ImGui::GetIO();
        io.AddKeyEvent(ImGuiMod_Ctrl, true);
        io.AddKeyEvent(ImGuiMod_Shift, isShiftDown);
        io.AddKeyEvent(ImGuiKey_S, true);
        f.Frame([&] { commands.ProcessShortcuts({}); });
        io.AddKeyEvent(ImGuiKey_S, false);
        io.AddKeyEvent(ImGuiMod_Ctrl, false);
        io.AddKeyEvent(ImGuiMod_Shift, false);
        for (int i = 0; i < 3; ++i) // Dear ImGui spreads the events over frames.
        {
            f.Frame([] {});
        }
    };
    press(true);
    CHECK(saved == 0);
    press(false);
    CHECK(saved == 1);
}
