#pragma once

#include <RealityEditorUI/Theme/FontRole.h>

namespace reality::editorui
{

// The text drawn during its life has that role.
//
//   {
//       const FontScope font(FontRole::Strong);
//       ImGui::TextUnformatted("Transform");
//   }
//
// Needs an EditorTheme. Threads: the Game Thread, during a frame of Dear ImGui.
class FontScope
{
public:
    explicit FontScope(FontRole role);
    ~FontScope();

    FontScope(const FontScope&) = delete;
    FontScope& operator=(const FontScope&) = delete;
};

} // namespace reality::editorui
