#pragma once

#include <imgui.h>

namespace reality::editorui
{
class CommandRegistry;
}

namespace reality::editor
{

// The row under the menu bar, as wide as the window: save, the transport of the simulation and, at the right, the
// preferences. Each button is a command: "scene.save", "playback.play", "playback.pause", "playback.stop" and
// "edit.preferences". One that does not exist or is not enabled is drawn disabled.
//
// Threads: the Game Thread, during a frame of Dear ImGui.
class LevelToolbar
{
public:
    // Returns its height.
    static float Draw(editorui::CommandRegistry& commands, const ImVec2& position, float width);
};

} // namespace reality::editor
