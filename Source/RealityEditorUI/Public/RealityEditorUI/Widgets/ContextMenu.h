#pragma once

#include <cstdint>

namespace reality::editorui
{

enum class ContextMenuTarget : std::uint8_t
{
    LastItem = 0,
    Window, // Its empty space: not over an item.
};

// The menu of the right button.
//
//   if (const ContextMenu menu("##EntityMenu"); menu.IsOpen())
//   {
//       if (MenuItem("Delete", Icon::Trash, "Del"))
//       {
//           ...
//       }
//   }
//
// Submenus and separators are those of Dear ImGui. Create it just after the item, on the stack: it ends the popup when
// destroyed. Threads: the Game Thread, during a frame of Dear ImGui.
class ContextMenu
{
public:
    explicit ContextMenu(const char* id, ContextMenuTarget target = ContextMenuTarget::LastItem);
    ~ContextMenu();

    ContextMenu(const ContextMenu&) = delete;
    ContextMenu& operator=(const ContextMenu&) = delete;

    bool IsOpen() const noexcept { return m_isOpen; }

private:
    bool m_isOpen = false;
};

} // namespace reality::editorui
