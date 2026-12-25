#pragma once

namespace reality::editor
{

// The content of a panel whose feature does not exist yet: it is in its place and says so.
//
// Threads: the Game Thread, during a frame of Dear ImGui.
class PlaceholderPanel
{
public:
    static void Draw(const char* text);
};

} // namespace reality::editor
