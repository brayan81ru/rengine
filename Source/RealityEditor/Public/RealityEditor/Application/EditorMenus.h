#pragma once

namespace reality::editor
{

class EditorShell;

// The menus of the previous editor: File, Edit, Create and Playback. The commands of what is not implemented yet are
// added here, disabled, so that each entry is already in its place; the ticket that implements one adds the command
// with the same id before Add, which then leaves it alone.
//
// Threads: the Game Thread, once, after the commands of the application.
class EditorMenus
{
public:
    static void Add(EditorShell& shell);
};

} // namespace reality::editor
