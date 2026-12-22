#pragma once

#include <RealityEditorUI/Icons/Icon.h>
#include <RealityEditorUI/Theme/MessageSeverity.h>

#include <imgui.h>

#include <optional>

namespace reality::editorui
{

// Drawing of icons. They need an EditorTheme whose fonts are in the atlas; without them nothing is drawn, but IconItem
// takes its space all the same. Threads: the Game Thread, during a frame of Dear ImGui.

Icon GetSeverityIcon(MessageSeverity severity) noexcept;

// Inside the square of side size at topLeft, without moving the cursor. What the glyph draws is centered, and its longest
// side takes 88 % of the square, so that all icons look the same size. The position is rounded to whole pixels.
void DrawIcon(ImDrawList& drawList, Icon icon, ImVec2 topLeft, float size, ImU32 color);

// As an item of the layout. size 0: the height of a line of text. Without color: EditorPalette::iconTint.
void IconItem(Icon icon, float size = 0.0f, std::optional<ImVec4> color = std::nullopt);

} // namespace reality::editorui
